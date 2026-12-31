#pragma once

#include "../Emulator/MXEmulatorSession.h"
#include "../MXMhsX.h"
#include "MXProcess.h"

#include <memory>
#include <vector>


namespace mx {

	class CEmulatedSearchSpace;

	/**
	 * Class CEmulatedProcess
	 * \brief A process that can be switched between its own memory and the memory it emulates.
	 *
	 * In emulation mode, the address space seen through the CProcess interface is built from the emulator's regions: the active region
	 *	occupies its own addresses, or, when every region is active (MX_ALL_REGIONS), the regions are placed one after the other, each on a
	 *	multiple of 256 bytes.  Reads, writes, and queries are routed to the emulator, so that searches, the hex editor, and everything
	 *	else that uses a CProcess work on emulated memory unchanged.
	 *
	 * Searches use a second address space (SearchSpace()) in which every region is always placed one after the other, whichever region
	 *	is active, so that search results stay valid when the active region changes.
	 **/
	class CEmulatedProcess : public CProcess {
	public :
		CEmulatedProcess();
		virtual ~CEmulatedProcess();


		// == Enumerations.
		/** Layout constants. */
		enum MX_LAYOUT : uint64_t {
			MX_L_STACK_ALIGN											= 0x100,				/**< Each region starts on a multiple of this when every region is active. */
			MX_L_STACK_MAX_REGION										= 0x0001000000000000ULL,	/**< The most bytes of one region mapped when every region is active. */
			MX_L_MAX_PROBES												= 32,					/**< The most reads made past unreadable bytes in one ReadWithAvailability(). */
			MX_L_PROBE_MS												= 100,					/**< The longest time, in milliseconds, one ReadWithAvailability() spends reading past unreadable bytes. */
			MX_L_CACHE_MS												= 16,					/**< How long, in milliseconds, the bytes of ReadWithAvailability() are reused. */
			MX_L_RECHECK_MS												= 1000,					/**< How long, in milliseconds, a process found not to be an emulator is believed before checking again. */
			MX_L_RETRY_MS												= 15000,				/**< How long, in milliseconds, after a process is opened that emulation mode is retried (see RetryEmulation()). */
		};


		// == Types.
		/** One region's place in the address space. */
		struct MX_SEGMENT {
			uint32_t													ui32Region = 0;			/**< The region. */
			uint64_t													ui64Offset = 0;			/**< The address of the region's first address in the address space. */
			uint64_t													ui64Size = 0;			/**< The number of bytes of the region in the address space. */
			uint64_t													ui64First = 0;			/**< The region's first address. */
			uint32_t													ui32Flags = 0;			/**< The region's flags. */
			bool														bReadOnly = false;		/**< True if the region is described as read-only. */
			CSecureWString												swsName;				/**< The region's name. */
		};


		// == Functions.
		/**
		 * Opens a process.  If emulation mode was on when the previous process was detached, it is turned back on when the new process is
		 *	an emulator.
		 *
		 * \param _dwId The ID of the process.
		 * \param _opmMode How the process is opened.
		 * \param _dwFlags The flags used with MX_OPM_FIXED.
		 * \return Returns true if the process was opened.
		 **/
		virtual bool													OpenProc( DWORD _dwId, MX_OPEN_PROC_MODE _opmMode, DWORD _dwFlags ) override;

		/**
		 * Detaches from the process and from its emulator.
		 **/
		virtual void													Detach() override;

		/**
		 * Reads memory.  The entire area must be readable or the operation fails.
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer Receives the bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
		 * \return Returns true if every byte was read.
		 **/
		virtual bool													ReadProcessMemory( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead ) const override;

		/**
		 * Writes memory.  The entire area must be writable or the operation fails.
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer The bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
		 * \return Returns true if every byte was written.
		 **/
		virtual bool													WriteProcessMemory( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten ) override;

		/**
		 * Changes the protection of pages.  Emulated memory has no protection to change, so in emulation mode nothing is changed.
		 *
		 * \param _ui64Address The address.
		 * \param _dwSize The number of bytes.
		 * \param _flNewProtect The new protection.
		 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
		 * \return Returns true in emulation mode if the address is mapped.
		 **/
		virtual bool													VirtualProtectEx( uint64_t _ui64Address, SIZE_T _dwSize, DWORD _flNewProtect, PDWORD _lpflOldProtect ) override;

		/**
		 * Makes a range readable.  In emulation mode nothing is changed.
		 *
		 * \param _ui64Address The address.
		 * \param _dwSize The number of bytes.
		 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
		 * \return Returns true in emulation mode if the address is mapped.
		 **/
		virtual bool													SetReadable( uint64_t _ui64Address, SIZE_T _dwSize, PDWORD _lpflOldProtect ) override;

		/**
		 * Makes a range writable.  In emulation mode nothing is changed and nothing needs to be restored.
		 *
		 * \param _ui64Address The address.
		 * \param _stSize The number of bytes.
		 * \param _vOldProtects Receives the protections to restore (none in emulation mode).
		 * \return Returns true in emulation mode if the address is mapped.
		 **/
		virtual bool													SetWriteableRanges( uint64_t _ui64Address, SIZE_T _stSize, std::vector<MX_PROT_RANGE> &_vOldProtects ) override;

		/**
		 * Describes the memory at an address.  In emulation mode, each mapped region is reported as committed private memory (read-only
		 *	if the emulator describes it so) and the space between regions as free.
		 *
		 * \param _ui64Address The address.
		 * \param _lpBuffer Receives the description.
		 * \return Returns false if the address is beyond the address space.
		 **/
		virtual bool													VirtualQueryEx( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer ) const override;

		/**
		 * Pauses the process.  In emulation mode the process is not paused, because the emulator must answer calls.
		 *
		 * \return Returns STATUS_SUCCESS if the process was paused.
		 **/
		virtual LONG													SuspendProcess() const override;

		/**
		 * Resumes the process.  A process paused before emulation mode was turned on is always resumed.
		 *
		 * \return Returns STATUS_SUCCESS if the process was resumed.
		 **/
		virtual LONG													ResumeProcess() const override;

		/**
		 * Determines whether the process exports the MHS X emulator interface (ReadEmulatedMemory() at least).
		 *
		 * \return Returns true if the process is an emulator.
		 **/
		virtual bool													IsEmulator() const override;

		/**
		 * Determines whether reads, writes, and queries go to the emulated memory.
		 *
		 * \return Returns true in emulation mode.
		 **/
		virtual bool													IsEmulated() const override;

		/**
		 * Switches between the process's own memory and its emulated memory.
		 *
		 * \param _bEmulated True for the emulated memory.
		 * \param _pswsError Receives the reason on failure, if not nullptr.
		 * \return Returns true if the process now uses the requested memory.
		 **/
		virtual bool													SetEmulated( bool _bEmulated, CSecureWString * _pswsError = nullptr ) override;

		/**
		 * Gets the state of the attachment to the emulator.
		 *
		 * \return Returns MX_ES_NONE outside of emulation mode.
		 **/
		virtual MX_EMULATOR_STATE										EmulatorState() const override;

		/**
		 * Gets a counter that changes whenever the layout of the address space changes.
		 *
		 * \return Returns the layout counter.
		 **/
		virtual uint64_t												EmulatorLayout() const override;

		/**
		 * Checks whether the emulator's regions changed and updates the layout if so.
		 *
		 * \param _bForce If true, everything is discovered again and applied immediately.
		 * \return Returns true if the layout changed.
		 **/
		virtual bool													RefreshEmulator( bool _bForce = false ) override;

		/**
		 * Gets the active region, or MX_ALL_REGIONS.
		 *
		 * \return Returns the active region.
		 **/
		virtual int32_t													ActiveRegion() const override;

		/**
		 * Selects the active region, or MX_ALL_REGIONS for every region one after the other.
		 *
		 * \param _i32Region The region or MX_ALL_REGIONS.
		 * \return Returns true if the region can be shown and is now active.
		 **/
		virtual bool													SetActiveRegion( int32_t _i32Region ) override;

		/**
		 * Gets every region of the emulator.
		 *
		 * \return Returns the regions, or none outside of emulation mode.
		 **/
		virtual std::vector<CEmulatorSession::MX_REGION>				EmulatedRegions() const override;

		/**
		 * Gets the guest processors of the emulator.
		 *
		 * \return Returns the processors, or an empty vector outside of emulation mode.
		 **/
		virtual std::vector<CEmulatorSession::MX_PROCESSOR>				EmulatedProcessors() const override;

		/**
		 * Reads a register of a guest processor by name.
		 *
		 * \param _ui32Processor The processor.
		 * \param _pcName The NUL-terminated name of the register.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the emulator supplied the register.
		 **/
		virtual bool													ReadEmulatedRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value ) const override;

		/**
		 * Asks the emulator which instruction a guest processor is executing.  PC is reported as it is on the current cycle, which can
		 *	be in the middle of an instruction; this gives the address of the instruction.
		 *
		 * \param _ui32Processor The processor.
		 * \param _iInstruction Receives the description.
		 * \return Returns true if the emulator described the instruction.
		 **/
		virtual bool													QueryEmulatedInstruction( uint32_t _ui32Processor, CEmulatorSession::MX_INSTRUCTION &_iInstruction ) const override;

		/**
		 * Describes the span of an emulated region containing an address: what is mapped there and the storage behind it
		 *	(QueryEmulatedMemory()).
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The address.
		 * \param _sSpan Receives the span.
		 * \return Returns true if the emulator described the span.
		 **/
		virtual bool													QueryEmulatedMemory( uint32_t _ui32Region, uint64_t _ui64Address, CEmulatorSession::MX_SPAN &_sSpan ) const override;

		/**
		 * Gets the counter that changes whenever the emulator's mappings change (GetEmulatedMemoryMapGeneration()).
		 *
		 * \param _ui64Generation Receives the counter.
		 * \return Returns true if the emulator supplied the counter.
		 **/
		virtual bool													EmulatedMapGeneration( uint64_t &_ui64Generation ) const override;

		/**
		 * Sets the range of a region whose range the emulator does not supply.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64First The first address.
		 * \param _ui64Last The last address (inclusive).
		 * \return Returns true if the range was set.
		 **/
		virtual bool													SetEmulatedRegionRange( uint32_t _ui32Region, uint64_t _ui64First, uint64_t _ui64Last ) override;

		/**
		 * Determines whether emulated memory can be written (WriteEmulatedMemory() is exported).
		 *
		 * \return Returns true if writes can be attempted.
		 **/
		virtual bool													CanWriteEmulatedMemory() const override;

		/**
		 * Determines whether a call into the emulator failed during the last ReadWithAvailability().
		 *
		 * \return Returns true if a call failed.
		 **/
		virtual bool													EmulatorReadFailed() const override;

		/**
		 * Gets the number of the emulator's regions.
		 *
		 * \return Returns the number of regions.
		 **/
		virtual uint32_t												TotalMemoryRegions() const override;

		/**
		 * Gets the inclusive bounds of a region.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64First Receives the first address.
		 * \param _ui64Last Receives the last address.
		 * \return Returns true if the bounds are known.
		 **/
		virtual bool													GetEmulatedMemoryRange( uint32_t _ui32Region, uint64_t &_ui64First, uint64_t &_ui64Last ) const override;

		/**
		 * Gets the name of a region.
		 *
		 * \param _ui32Region The region.
		 * \return Returns the name.
		 **/
		virtual CSecureWString											GetEmulatedMemoryRegionName( uint32_t _ui32Region ) const override;

		/**
		 * Gets the capabilities of a region.
		 *
		 * \param _ui32Region The region.
		 * \return Returns MHSX_EMU_MEMORY_FLAGS values, or 0 if unknown.
		 **/
		virtual uint32_t												GetEmulatedMemoryRegionFlags( uint32_t _ui32Region ) const override;

		/**
		 * Gets the bits in one native address unit of a region.
		 *
		 * \param _ui32Region The region.
		 * \return Returns the bits per address unit.
		 **/
		virtual uint32_t												GetEmulatedMemoryAddressUnitBits( uint32_t _ui32Region ) const override;

		/**
		 * Reads emulated memory.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The first address.
		 * \param _ui64Total The number of bytes.
		 * \param _pvDst Receives the bytes.
		 * \return Returns the number of bytes read from the start.
		 **/
		virtual uint64_t												ReadEmulatedMemory( uint32_t _ui32Region, uint64_t _ui64Address, uint64_t _ui64Total, void * _pvDst ) const override;

		/**
		 * Writes emulated memory.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The first address.
		 * \param _ui64Total The number of bytes.
		 * \param _pvSrc The bytes.
		 * \return Returns the number of bytes written from the start.
		 **/
		virtual uint64_t												WriteEmulatedMemory( uint32_t _ui32Region, uint64_t _ui64Address, uint64_t _ui64Total, const void * _pvSrc ) override;

		/**
		 * Gets the size of the address space.
		 *
		 * \return Returns the end of the last mapped region in emulation mode.
		 **/
		virtual uint64_t												AddressSpaceSize() const override;

		/**
		 * Gets the address viewers start at.
		 *
		 * \return Returns the start of the first mapped region in emulation mode.
		 **/
		virtual uint64_t												DefaultAddress() const override;

		/**
		 * Reads bytes for display, noting which bytes could be read.  Bytes that cannot be read are 0xFF.  In emulation mode, reading continues
		 *	past bytes the emulator does not supply, within limits of time and calls.
		 *
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives _sSize bytes.
		 * \param _sSize The number of bytes.
		 * \param _pui8Avail If not nullptr, receives _sSize values: 1 for each byte that was read and 0 for each that was not.
		 * \return Returns false if a call into the emulator failed.
		 **/
		virtual bool													ReadWithAvailability( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize, uint8_t * _pui8Avail ) const override;

		/**
		 * Finds the region and region address of an address of the address space.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Region Receives the region.
		 * \param _ui64RegionAddress Receives the address in the region.
		 * \return Returns true if the address is mapped.
		 **/
		virtual bool													LocateAddress( uint64_t _ui64Address, uint32_t &_ui32Region, uint64_t &_ui64RegionAddress ) const override;

		/**
		 * Gets the address in the address space of an address of a region.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64RegionAddress The address in the region.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the address is mapped.
		 **/
		virtual bool													AddressOf( uint32_t _ui32Region, uint64_t _ui64RegionAddress, uint64_t &_ui64Address ) const override;

		/**
		 * Describes an address of the address space.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the region's name and the address, such as CPU Bus:$8000, or an empty string outside of emulation mode.
		 **/
		virtual CSecureWString											DescribeAddress( uint64_t _ui64Address ) const override;

		/**
		 * Gets the address shown for an address of the address space when every region is active.
		 *
		 * \param _ui64Address The address.
		 * \param _ui64Shown Receives the address in its region.
		 * \return Returns true if every region is active.
		 **/
		virtual bool													DisplayAddress( uint64_t _ui64Address, uint64_t &_ui64Shown ) const override;

		/**
		 * Gets the largest address DisplayAddress() can return.
		 *
		 * \param _ui64Max Receives the largest address.
		 * \return Returns true if every region is active and at least one is mapped.
		 **/
		virtual bool													DisplayAddressLimit( uint64_t &_ui64Max ) const override;

		/**
		 * Gets the addresses at which regions start when every region is active.
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vStarts Receives the addresses in [_ui64Start, _ui64End) at which a region (other than the first) starts.
		 * \return Returns true if every region is active.
		 **/
		virtual bool													SegmentStarts( uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint64_t> &_vStarts ) const override;

		/**
		 * Gets the address space searches use: in emulation mode, every region the emulator shows, one after the other in region order,
		 *	whichever region is active.
		 *
		 * \return Returns the search space in emulation mode, otherwise this object.
		 **/
		virtual CProcess *												SearchSpace() override;

		/**
		 * Gets the address space searches use (see SearchSpace()).
		 *
		 * \return Returns the search space in emulation mode, otherwise this object.
		 **/
		virtual const CProcess *										SearchSpace() const override;

		/**
		 * Gets a value that changes whenever the layout of SearchSpace() changes.
		 *
		 * \return Returns a nonzero value in emulation mode, otherwise 0.
		 **/
		virtual uint64_t												SearchSpaceKey() const override;

		/**
		 * Finds the region that holds an address of SearchSpace().
		 *
		 * \param _ui64Address The address in SearchSpace().
		 * \param _ssSegment Receives the region's place in SearchSpace().
		 * \return Returns true if the address is in a region.
		 **/
		virtual bool													SearchSpaceSegment( uint64_t _ui64Address, MX_SPACE_SEGMENT &_ssSegment ) const override;

		/**
		 * Gets the address in SearchSpace() of an address of a region.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64RegionAddress The address in the region.
		 * \param _ui64Address Receives the address in SearchSpace().
		 * \return Returns true if the region is in SearchSpace() and holds the address.
		 **/
		virtual bool													SearchSpaceAddressOf( uint32_t _ui32Region, uint64_t _ui64RegionAddress, uint64_t &_ui64Address ) const override;

		/**
		 * Gets the parts of SearchSpace() a new search covers: the addresses from _ui64From up to (not including) _ui64To of the active
		 *	region, or of every region when every region is active.
		 *
		 * \param _ui64From The first region address.
		 * \param _ui64To The region address after the last.
		 * \param _vRanges Receives the ranges of SearchSpace(), in order.
		 * \return Returns true in emulation mode.
		 **/
		virtual bool													SearchSpaceRanges( uint64_t _ui64From, uint64_t _ui64To, std::vector<MX_ADDRESS_RANGE> &_vRanges ) const override;

		/**
		 * Gets the default range of a new search.  In emulation mode this is from the lowest first address to just past the highest last
		 *	address of the active region, or of every region when every region is active.
		 *
		 * \param _ui64From Receives the first address.
		 * \param _ui64To Receives the address after the last.
		 **/
		virtual void													DefaultSearchRange( uint64_t &_ui64From, uint64_t &_ui64To ) const override;

		/**
		 * Reads memory of SearchSpace().  The entire area must be readable or the operation fails.
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer Receives the bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
		 * \return Returns true if every byte was read.
		 **/
		bool															ReadSearchSpace( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead ) const;

		/**
		 * Writes memory of SearchSpace().  The entire area must be writable or the operation fails.
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer The bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
		 * \return Returns true if every byte was written.
		 **/
		bool															WriteSearchSpace( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten );

		/**
		 * Describes the memory at an address of SearchSpace().
		 *
		 * \param _ui64Address The address.
		 * \param _lpBuffer Receives the description.
		 * \return Returns false if the address is beyond SearchSpace() or outside of emulation mode.
		 **/
		bool															QuerySearchSpace( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer ) const;

		/**
		 * Determines whether emulation mode should be turned back on but has not been yet: emulation mode was on when the previous process
		 *	closed, and the process opened since (within MX_L_RETRY_MS) has not yet been found to be an emulator.  A process that was just
		 *	started may not show its exports until it has finished loading.
		 *
		 * \return Returns true if RetryEmulation() should be called again.
		 **/
		bool															EmulationPending() const;

		/**
		 * Tries again to turn emulation mode back on (see EmulationPending()).
		 *
		 * \return Returns true if emulation mode was turned on.
		 **/
		bool															RetryEmulation();

		/**
		 * Gets the mapped regions.
		 *
		 * \return Returns a copy of the segments, in order.
		 **/
		std::vector<MX_SEGMENT>											Segments() const;

		/**
		 * Gets the attachment to the emulator.
		 *
		 * \return Returns the session, or nullptr outside of emulation mode.
		 **/
		std::shared_ptr<CEmulatorSession>								Session() const;


	protected :
		// == Members.
		/** The attachment to the emulator. */
		std::shared_ptr<CEmulatorSession>								m_spSession;
		/** The mapped regions. */
		std::vector<MX_SEGMENT>											m_vSegments;
		/** Every viewable region, one after the other: the layout of SearchSpace(). */
		std::vector<MX_SEGMENT>											m_vSearchSegments;
		/** The size of SearchSpace(). */
		uint64_t														m_ui64SearchSize = 0;
		/** Identifies the layout of SearchSpace() (0 outside of emulation mode). */
		uint64_t														m_ui64SearchKey = 0;
		/** The address space searches use. */
		std::unique_ptr<CEmulatedSearchSpace>							m_upSearchSpace;
		/** The end of the last mapped region. */
		uint64_t														m_ui64Size = 0;
		/** The session's layout counter when the layout was built. */
		uint64_t														m_ui64SessionLayout = UINT64_MAX;
		/** The layout counter. */
		uint64_t														m_ui64Layout = 1;
		/** The active region, or MX_ALL_REGIONS. */
		int32_t															m_i32Region = MX_ALL_REGIONS;
		/** True in emulation mode. */
		bool															m_bEmulated = false;
		/** True if emulation mode is turned back on when an emulator is opened again. */
		bool															m_bWantEmulated = false;
		/** The process whose emulator status is cached. */
		mutable DWORD													m_dwEmulatorCheckId = DWINVALID;
		/** The cached emulator status of m_dwEmulatorCheckId. */
		mutable bool													m_bEmulatorCheck = false;
		/** When the emulator status was checked (GetTickCount64()). */
		mutable uint64_t												m_ui64EmulatorCheckTick = 0;
		/** When the process was opened (GetTickCount64()). */
		uint64_t														m_ui64OpenTick = 0;
		/** The number of times the process was paused and not yet resumed. */
		mutable int32_t													m_i32Suspends = 0;
		/** True if a call failed during the last ReadWithAvailability(). */
		mutable bool													m_bLastReadFailed = false;
		/** The address of the cached bytes. */
		mutable uint64_t												m_ui64CacheAddr = 0;
		/** The layout of the cached bytes. */
		mutable uint64_t												m_ui64CacheLayout = 0;
		/** When the cached bytes were read (GetTickCount64()). */
		mutable uint64_t												m_ui64CacheTick = 0;
		/** The cached bytes. */
		mutable std::vector<uint8_t>									m_vCacheData;
		/** Which of the cached bytes were read. */
		mutable std::vector<uint8_t>									m_vCacheAvail;
		/** True if the cached bytes can be used. */
		mutable bool													m_bCacheValid = false;


		// == Functions.
		/**
		 * Builds the layout from the session's regions.  Call with m_csCrit held.
		 **/
		void															BuildLayout();

		/**
		 * Rebuilds the layout if the session's regions changed.  Call with m_csCrit held.
		 *
		 * \return Returns true if the layout changed.
		 **/
		bool															SyncLayout();

		/**
		 * Leaves emulation mode and forgets the emulator.  Call with m_csCrit held.
		 **/
		void															DropEmulation();

		/**
		 * Finds the segment that holds an address.  Call with m_csCrit held.
		 *
		 * \param _ui64Address The address.
		 * \param _bSearch True to look in SearchSpace() instead of the address space.
		 * \return Returns the index of the segment, or SIZE_MAX if the address is not mapped.
		 **/
		size_t															FindSegment( uint64_t _ui64Address, bool _bSearch = false ) const;

		/**
		 * Gets the segments that overlap a range, and the session.
		 *
		 * \param _ui64Address The start of the range.
		 * \param _ui64Size The size of the range.
		 * \param _vSegments Receives the segments, in order.
		 * \param _bSearch True to look in SearchSpace() instead of the address space.
		 * \return Returns the session, or nullptr outside of emulation mode.
		 **/
		std::shared_ptr<CEmulatorSession>								SegmentsIn( uint64_t _ui64Address, uint64_t _ui64Size, std::vector<MX_SEGMENT> &_vSegments, bool _bSearch = false ) const;

		/**
		 * Reads memory of the address space or of SearchSpace().
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer Receives the bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
		 * \param _bSearch True to read SearchSpace().
		 * \return Returns true if every byte was read.
		 **/
		bool															ReadSegments( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead, bool _bSearch ) const;

		/**
		 * Writes memory of the address space or of SearchSpace().
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer The bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
		 * \param _bSearch True to write SearchSpace().
		 * \return Returns true if every byte was written.
		 **/
		bool															WriteSegments( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten, bool _bSearch );

		/**
		 * Describes the memory at an address of the address space or of SearchSpace().
		 *
		 * \param _ui64Address The address.
		 * \param _lpBuffer Receives the description.
		 * \param _bSearch True to describe SearchSpace().
		 * \return Returns false if the address is beyond the space.
		 **/
		bool															QuerySegments( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer, bool _bSearch ) const;

		/**
		 * Gets a copy of one region.
		 *
		 * \param _ui32Region The region.
		 * \param _rRegion Receives the region.
		 * \return Returns true if the region exists.
		 **/
		bool															RegionAt( uint32_t _ui32Region, CEmulatorSession::MX_REGION &_rRegion ) const;

		/**
		 * Reads part of one region, reading past unreadable bytes when possible.
		 *
		 * \param _spSession The session.
		 * \param _ui32Region The region.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _pui8Avail Receives 1 for each byte read.
		 * \param _ui64Size The number of bytes.
		 * \param _ui32Probes The reads remaining for reading past unreadable bytes.
		 * \param _ui64Deadline The GetTickCount64() time after which no more reads are made past unreadable bytes.
		 * \return Returns false if a call failed.
		 **/
		static bool														ReadRegion( CEmulatorSession &_spSession, uint32_t _ui32Region, uint64_t _ui64Address, uint8_t * _pui8Dst, uint8_t * _pui8Avail, uint64_t _ui64Size, uint32_t &_ui32Probes, uint64_t _ui64Deadline );

		/**
		 * Gets the protection reported for a segment.
		 *
		 * \param _sSegment The segment.
		 * \return Returns a PAGE_* value.
		 **/
		static DWORD													SegmentProtect( const MX_SEGMENT &_sSegment );
	};


	/**
	 * Class CEmulatedSearchSpace
	 * \brief The address space searches use in emulation mode (see CEmulatedProcess::SearchSpace()).
	 *
	 * Every region the emulator shows is placed one after the other in region order, each on a multiple of 256 bytes, whichever region
	 *	is active.  Reads, writes, and queries are routed to the emulator through the CEmulatedProcess that owns this object.
	 **/
	class CEmulatedSearchSpace : public CProcess {
	public :
		CEmulatedSearchSpace( CEmulatedProcess * _pepOwner );
		virtual ~CEmulatedSearchSpace();


		// == Functions.
		/**
		 * Reads memory.  The entire area must be readable or the operation fails.
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer Receives the bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
		 * \return Returns true if every byte was read.
		 **/
		virtual bool													ReadProcessMemory( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead ) const override;

		/**
		 * Writes memory.  The entire area must be writable or the operation fails.
		 *
		 * \param _ui64BaseAddress The address of the first byte.
		 * \param _lpBuffer The bytes.
		 * \param _nSize The number of bytes.
		 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
		 * \return Returns true if every byte was written.
		 **/
		virtual bool													WriteProcessMemory( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten ) override;

		/**
		 * Changes the protection of pages.  Emulated memory has no protection to change.
		 *
		 * \param _ui64Address The address.
		 * \param _dwSize The number of bytes.
		 * \param _flNewProtect The new protection.
		 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
		 * \return Returns true if the address is mapped.
		 **/
		virtual bool													VirtualProtectEx( uint64_t _ui64Address, SIZE_T _dwSize, DWORD _flNewProtect, PDWORD _lpflOldProtect ) override;

		/**
		 * Makes a range readable.  Nothing is changed.
		 *
		 * \param _ui64Address The address.
		 * \param _dwSize The number of bytes.
		 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
		 * \return Returns true if the address is mapped.
		 **/
		virtual bool													SetReadable( uint64_t _ui64Address, SIZE_T _dwSize, PDWORD _lpflOldProtect ) override;

		/**
		 * Makes a range writable.  Nothing is changed and nothing needs to be restored.
		 *
		 * \param _ui64Address The address.
		 * \param _stSize The number of bytes.
		 * \param _vOldProtects Receives the protections to restore (none).
		 * \return Returns true if the address is mapped.
		 **/
		virtual bool													SetWriteableRanges( uint64_t _ui64Address, SIZE_T _stSize, std::vector<MX_PROT_RANGE> &_vOldProtects ) override;

		/**
		 * Describes the memory at an address.  Each region is reported as committed private memory and the space between regions as free.
		 *
		 * \param _ui64Address The address.
		 * \param _lpBuffer Receives the description.
		 * \return Returns false if the address is beyond the address space.
		 **/
		virtual bool													VirtualQueryEx( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer ) const override;

		/**
		 * Determines whether the emulator process is running under WOW64.
		 *
		 * \return Returns the answer of the owner.
		 **/
		virtual bool													IsWow64Process() const override;

		/**
		 * Determines whether the emulator process uses a 32-bit address space.
		 *
		 * \return Returns the answer of the owner.
		 **/
		virtual bool													Is32Bit() const override;

		/**
		 * Determines whether this is emulated memory.
		 *
		 * \return Returns true while the owner is in emulation mode.
		 **/
		virtual bool													IsEmulated() const override;

		/**
		 * Gets the size of the address space.
		 *
		 * \return Returns the end of the last region.
		 **/
		virtual uint64_t												AddressSpaceSize() const override;

		/**
		 * Gets the address space searches use.
		 *
		 * \return Returns this object.
		 **/
		virtual CProcess *												SearchSpace() override { return this; }

		/**
		 * Gets the address space searches use.
		 *
		 * \return Returns this object.
		 **/
		virtual const CProcess *										SearchSpace() const override { return this; }

		/**
		 * Gets a value that changes whenever the layout of the address space changes.
		 *
		 * \return Returns the owner's SearchSpaceKey().
		 **/
		virtual uint64_t												SearchSpaceKey() const override;

		/**
		 * Finds the region that holds an address.
		 *
		 * \param _ui64Address The address.
		 * \param _ssSegment Receives the region's place in the address space.
		 * \return Returns true if the address is in a region.
		 **/
		virtual bool													SearchSpaceSegment( uint64_t _ui64Address, MX_SPACE_SEGMENT &_ssSegment ) const override;

		/**
		 * Gets the address of an address of a region.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64RegionAddress The address in the region.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the region holds the address.
		 **/
		virtual bool													SearchSpaceAddressOf( uint32_t _ui32Region, uint64_t _ui64RegionAddress, uint64_t &_ui64Address ) const override;


	protected :
		// == Members.
		/** The process that owns this object. */
		CEmulatedProcess *												m_pepOwner;
	};

}	// namespace mx
