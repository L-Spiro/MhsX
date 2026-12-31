#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureString.h"
#include "../Strings/MXSecureWString.h"
#include "MXRemoteCall.h"

#include <mutex>
#include <vector>


namespace mx {

	/**
	 * Class CEmulatorSession
	 * \brief An attachment to an emulator that exports the MHS X emulator interface (see MhsXEmulatorApi.h).
	 *
	 * Finds the interface's functions among the exports of the emulator's executable, discovers its memory regions, and reads and
	 *	writes emulated memory by calling the exports inside the emulator's process.  Missing optional exports get the defaults
	 *	described by the interface.  Every function may be called from any thread; calls are serialized.
	 **/
	class CEmulatorSession {
	public :
		CEmulatorSession() {}
		~CEmulatorSession();


		// == Enumerations.
		/** The exports of the interface. */
		enum MX_EXPORTS : uint32_t {
			MX_E_READ_MEMORY,
			MX_E_WRITE_MEMORY,
			MX_E_TOTAL_REGIONS,
			MX_E_MEMORY_RANGE,
			MX_E_REGION_NAME,
			MX_E_REGION_FLAGS,
			MX_E_ADDRESS_UNIT_BITS,
			MX_E_QUERY_MEMORY,
			MX_E_MAP_GENERATION,
			MX_E_READ_BUS,
			MX_E_WRITE_BUS,
			MX_E_TOTAL_PROCESSORS,
			MX_E_PROCESSOR_TYPE,
			MX_E_PROCESSOR_NAME,
			MX_E_PROCESSOR_REGION,
			MX_E_READ_REGISTER,
			MX_E_WRITE_REGISTER,
			MX_E_READ_REGISTER_BYTES,
			MX_E_INSTRUCTION_HOOK,
			MX_E_QUERY_INSTRUCTION,
			MX_E_TOTAL
		};

		/** The state of the attachment. */
		enum MX_STATE : uint8_t {
			MX_ST_DETACHED,												/**< Not attached. */
			MX_ST_READY,												/**< Attached and responding. */
			MX_ST_NOT_RESPONDING,										/**< A call did not return in time (and may still be running). */
			MX_ST_FAILED,												/**< Calls could not be made. */
			MX_ST_EXITED,												/**< The emulator process has exited. */
		};

		/** Limits. */
		enum MX_LIMITS : uint32_t {
			MX_MAX_REGIONS												= 256,					/**< The most regions accepted from TotalMemoryRegions(). */
			MX_MAX_NAME													= 256,					/**< The most bytes of a name read from the emulator. */
			MX_MAX_PROCESSORS											= 64,					/**< The most processors accepted from TotalEmulatedProcessors(). */
			MX_CALL_TIMEOUT												= 1000,					/**< The longest wait for a call, in milliseconds. */
		};


		// == Types.
		/** A guest processor. */
		struct MX_PROCESSOR {
			CSecureWString												swsType;									/**< The instruction set (GetEmulatedProcessorType(), such as 6502), or empty if unknown. */
			CSecureWString												swsName;									/**< The display name (GetEmulatedProcessorName(), such as Ricoh 2A03), or empty if unknown. */
			uint32_t													ui32Region = 0;								/**< The region the processor fetches instructions from. */
		};

		/** The instruction a guest processor is executing (see QueryInstruction()). */
		struct MX_INSTRUCTION {
			uint64_t													ui64Address = 0;							/**< The address of the instruction: PC as it was when the processor began it. */
			uint64_t													ui64Cycles = 0;								/**< The number of the instruction's cycles that have been performed (0 if unknown). */
			uint32_t													ui32Flags = 0;								/**< MHSX_EMU_INSTRUCTION_FLAGS values. */
		};

		/** A span of a region with uniform properties (see QueryMemory()). */
		struct MX_SPAN {
			uint64_t													ui64First = 0;								/**< The first address of the span. */
			uint64_t													ui64Last = 0;								/**< The last address of the span (inclusive). */
			uint32_t													ui32Flags = 0;								/**< MHSX_EMU_MEMORY_FLAGS values (0 for a known unmapped span). */
			uint32_t													ui32BackingRegion = 0xFFFFFFFFU;			/**< The region holding the span's backing storage, or MHSX_EMU_NO_REGION. */
			uint64_t													ui64BackingAddress = 0;						/**< The backing address of ui64First. */
		};

		/** A memory region. */
		struct MX_REGION {
			CSecureWString												swsName;									/**< The display name. */
			uint32_t													ui32Flags = 0;								/**< MHSX_EMU_MEMORY_FLAGS values (0 if unknown). */
			uint32_t													ui32UnitBits = 8;							/**< Bits per native address unit. */
			uint64_t													ui64First = 0;								/**< The first address. */
			uint64_t													ui64Last = 0;								/**< The last address (inclusive). */
			bool														bHasRange = false;							/**< True if ui64First and ui64Last are known. */
			bool														bRangeFromUser = false;						/**< True if the range was entered by the user. */
			bool														bNamed = false;								/**< True if the emulator supplied the name. */


			// == Functions.
			/**
			 * Gets the number of addresses in the region.
			 *
			 * \return Returns the number of addresses, at most UINT64_MAX, or 0 if the range is unknown.
			 **/
			uint64_t													Size() const {
				if ( !bHasRange || ui64Last < ui64First ) { return 0; }
				const uint64_t ui64Span = ui64Last - ui64First;
				return ui64Span == UINT64_MAX ? UINT64_MAX : ui64Span + 1;
			}

			/**
			 * Determines whether the region can be shown as bytes (8-bit address units with a known range).
			 *
			 * \return Returns true if the hex editor can show the region.
			 **/
			bool														Viewable() const { return bHasRange && ui32UnitBits == 8 && Size() != 0; }

			/**
			 * Determines whether the region's metadata says it cannot be written (flags known and MHSX_EMF_WRITE missing).
			 *
			 * \return Returns true if the region is described as read-only.
			 **/
			bool														DescribedReadOnly() const;

			/**
			 * Determines whether two regions describe the same thing.
			 *
			 * \param _rOther The region to compare.
			 * \return Returns true if the names, flags, unit sizes, and ranges match.
			 **/
			bool														operator == ( const MX_REGION &_rOther ) const {
				return swsName == _rOther.swsName && ui32Flags == _rOther.ui32Flags && ui32UnitBits == _rOther.ui32UnitBits &&
					bHasRange == _rOther.bHasRange && ui64First == _rOther.ui64First && ui64Last == _rOther.ui64Last;
			}
		};


		// == Functions.
		/**
		 * Determines whether a process exports ReadEmulatedMemory() from its executable.  Only reads the process's memory.
		 *
		 * \param _dwPid The ID of the process.
		 * \return Returns true if the process can be used as an emulator.
		 **/
		static bool														ProcessIsEmulator( DWORD _dwPid );

		/**
		 * Attaches to an emulator.
		 *
		 * \param _dwPid The ID of the emulator's process.
		 * \param _swsError Receives the reason on failure.
		 * \return Returns true if the emulator was attached and its regions were discovered.
		 **/
		bool															Attach( DWORD _dwPid, CSecureWString &_swsError );

		/**
		 * Detaches from the emulator.
		 **/
		void															Detach();

		/**
		 * Checks whether the regions changed (after a game is loaded or closed, etc.) and discovers them again if so.
		 *
		 * A periodic check (_bForce false) only asks for the number of regions and their ranges, and applies a change only after
		 *	seeing the same new regions on two checks in a row, so that a momentary answer (an emulator busy loading a game, say) does
		 *	not make the regions disappear and reappear.  A forced check discovers everything and applies it at once.
		 *
		 * \param _bForce If true, everything is discovered and applied immediately.
		 * \return Returns true if the regions changed.
		 **/
		bool															Refresh( bool _bForce = false );

		/**
		 * Gets the regions found by the last Attach() or Refresh().
		 *
		 * \return Returns a copy of the regions.
		 **/
		std::vector<MX_REGION>											Regions() const;

		/**
		 * Gets a counter that changes each time the regions change.
		 *
		 * \return Returns the layout counter.
		 **/
		uint64_t														Layout() const { std::lock_guard<std::recursive_mutex> lgLock( m_rmLock ); return m_ui64Layout; }

		/**
		 * Sets the range of a region whose range the emulator does not supply.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64First The first address.
		 * \param _ui64Last The last address (inclusive).
		 * \return Returns true if the range was set.
		 **/
		bool															SetUserRange( uint32_t _ui32Region, uint64_t _ui64First, uint64_t _ui64Last );

		/**
		 * Asks the emulator for its guest processors.  An emulator that does not export TotalEmulatedProcessors() is taken to have one
		 *	processor of unknown type that fetches from region 0.
		 *
		 * \param _vProcessors Receives the processors.
		 * \return Returns false if a call failed.
		 **/
		bool															Processors( std::vector<MX_PROCESSOR> &_vProcessors );

		/**
		 * Reads a register of a guest processor by name.
		 *
		 * \param _ui32Processor The processor.
		 * \param _pcName The NUL-terminated name of the register (A, X, Y, SP, P, PC for a 6502).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the emulator supplied the register.
		 **/
		bool															ReadRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value );

		/**
		 * Asks the emulator which instruction a guest processor is executing (QueryEmulatedInstruction()).  PC (from ReadRegister()) is
		 *	reported as it is on the current cycle, which can be in the middle of an instruction; this gives the address of the instruction.
		 *
		 * \param _ui32Processor The processor.
		 * \param _iInstruction Receives the description.
		 * \return Returns true if the emulator exports QueryEmulatedInstruction() and described the instruction.
		 **/
		bool															QueryInstruction( uint32_t _ui32Processor, MX_INSTRUCTION &_iInstruction );

		/**
		 * Describes the span of a region containing an address (QueryEmulatedMemory()): what is mapped there and the storage behind
		 *	it.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The address.
		 * \param _sSpan Receives the span.
		 * \return Returns true if the emulator exports QueryEmulatedMemory() and described a span containing the address.
		 **/
		bool															QueryMemory( uint32_t _ui32Region, uint64_t _ui64Address, MX_SPAN &_sSpan );

		/**
		 * Gets the counter that changes whenever mappings change (GetEmulatedMemoryMapGeneration()).
		 *
		 * \param _ui64Generation Receives the counter.
		 * \return Returns true if the emulator exports GetEmulatedMemoryMapGeneration() and the call succeeded.
		 **/
		bool															MapGeneration( uint64_t &_ui64Generation );

		/**
		 * Determines whether an export was found.
		 *
		 * \param _eExport The export.
		 * \return Returns true if the emulator exports the function.
		 **/
		bool															HasExport( MX_EXPORTS _eExport ) const;

		/**
		 * Determines whether emulated memory can be written (WriteEmulatedMemory() is exported).
		 *
		 * \return Returns true if writes can be attempted.
		 **/
		bool															CanWrite() const { return HasExport( MX_E_WRITE_MEMORY ); }

		/**
		 * Reads emulated memory.  Reads as much of the contiguous prefix as the emulator supplies, in chunks.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst The buffer that receives the bytes.
		 * \param _ui64Total The number of bytes to read.
		 * \param _bTransportError Receives true if a call failed (rather than the emulator supplying fewer bytes).
		 * \return Returns the number of bytes read from the start of the request.
		 **/
		uint64_t														ReadMemory( uint32_t _ui32Region, uint64_t _ui64Address, uint8_t * _pui8Dst, uint64_t _ui64Total, bool &_bTransportError );

		/**
		 * Writes emulated memory.  Writes as much of the contiguous prefix as the emulator accepts, in chunks.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The first address.
		 * \param _pui8Src The bytes to write.
		 * \param _ui64Total The number of bytes to write.
		 * \param _bTransportError Receives true if a call failed (rather than the emulator accepting fewer bytes).
		 * \return Returns the number of bytes written from the start of the request.
		 **/
		uint64_t														WriteMemory( uint32_t _ui32Region, uint64_t _ui64Address, const uint8_t * _pui8Src, uint64_t _ui64Total, bool &_bTransportError );

		/**
		 * Gets the state of the attachment.
		 *
		 * \return Returns the state.
		 **/
		MX_STATE														State() const;

		/**
		 * Gets the ID of the emulator's process.
		 *
		 * \return Returns the process ID, or 0 if not attached.
		 **/
		DWORD															ProcessId() const { std::lock_guard<std::recursive_mutex> lgLock( m_rmLock ); return m_dwPid; }

		/**
		 * Gets the file name of the emulator's executable.
		 *
		 * \return Returns the file name.
		 **/
		CSecureWString													ProcessName() const { std::lock_guard<std::recursive_mutex> lgLock( m_rmLock ); return m_swsProcessName; }

		/**
		 * Gets the full path of the emulator's executable.
		 *
		 * \return Returns the path.
		 **/
		CSecureWString													ProcessPath() const { std::lock_guard<std::recursive_mutex> lgLock( m_rmLock ); return m_swsProcessPath; }

		/**
		 * Gets the number of exports found.
		 *
		 * \return Returns how many of the interface's functions the emulator exports.
		 **/
		uint32_t														ExportCount() const;

		/**
		 * Determines whether the target is a 32-bit process.
		 *
		 * \return Returns true if the emulator is 32-bit.
		 **/
		bool															Target32() const { std::lock_guard<std::recursive_mutex> lgLock( m_rmLock ); return m_rcCall.PointerSize() == 4; }

		/**
		 * Gets the decrypted name of an export.
		 *
		 * \param _eExport The export.
		 * \return Returns the name.
		 **/
		static CSecureString											ExportName( MX_EXPORTS _eExport );

		/**
		 * Finds the interface's exports in a process's executable by reading its export table.
		 *
		 * \param _hProcess The process (with read and query access).
		 * \param _dwPid The ID of the process.
		 * \param _pui64Exports Receives MX_E_TOTAL addresses (0 for exports that were not found).
		 * \return Returns true if the executable's export table was read.
		 **/
		static bool														FindExports( HANDLE _hProcess, DWORD _dwPid, uint64_t * _pui64Exports );


	protected :
		// == Members.
		/** Serializes everything. */
		mutable std::recursive_mutex									m_rmLock;
		/** Calls functions in the emulator. */
		CRemoteCall														m_rcCall;
		/** The addresses of the exports (0 if not exported). */
		uint64_t														m_ui64Exports[MX_E_TOTAL] = {};
		/** The regions. */
		std::vector<MX_REGION>											m_vRegions;
		/** The ID of the emulator's process. */
		DWORD															m_dwPid = 0;
		/** The file name of the emulator's executable. */
		CSecureWString													m_swsProcessName;
		/** The full path of the emulator's executable. */
		CSecureWString													m_swsProcessPath;
		/** Changes each time the regions change. */
		uint64_t														m_ui64Layout = 0;
		/** The state of the attachment. */
		MX_STATE														m_sState = MX_ST_DETACHED;
		/** Regions seen by the last periodic check that differ from m_vRegions, waiting to be seen again. */
		std::vector<MX_REGION>											m_vPending;
		/** True if m_vPending holds regions waiting to be confirmed. */
		bool															m_bPending = false;


		// == Functions.
		/**
		 * Calls an export and updates the state.
		 *
		 * \param _eExport The export.
		 * \param _paArgs The arguments.
		 * \param _sArgs The number of arguments.
		 * \param _ui64Ret Receives the return value.
		 * \return Returns true if the function was called and returned.
		 **/
		bool															CallExport( MX_EXPORTS _eExport, const CRemoteCall::MX_ARG * _paArgs, size_t _sArgs, uint64_t &_ui64Ret );

		/**
		 * Reads a NUL-terminated UTF-8 string from the emulator.
		 *
		 * \param _ui64Addr The address of the string in the emulator.
		 * \param _swsRet Receives the string.
		 * \return Returns true if a valid, non-empty string was read.
		 **/
		bool															ReadRemoteString( uint64_t _ui64Addr, CSecureWString &_swsRet );

		/**
		 * Discovers the regions.
		 *
		 * \param _vRegions Receives the regions.
		 * \return Returns false if a call failed.
		 **/
		bool															Discover( std::vector<MX_REGION> &_vRegions );

		/**
		 * Asks only for the number of regions and their ranges, and compares them with m_vRegions.
		 *
		 * \param _bChanged Receives true if anything differs.
		 * \return Returns false if a call failed.
		 **/
		bool															QuickCheck( bool &_bChanged );

		/**
		 * Keeps the ranges entered by the user for regions that are still the same.
		 *
		 * \param _vRegions The newly discovered regions.
		 **/
		void															KeepUserRanges( std::vector<MX_REGION> &_vRegions ) const;
	};

}	// namespace mx
