#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <Helpers/LSWHelpers.h>

#include <cstdint>


namespace mx {

	/**
	 * Class CRemoteCall
	 * \brief Calls exported C functions inside another process.
	 *
	 * A small stub written into the target process calls a function with up to 4 integer arguments (x64) or up to 16 dwords of
	 *	arguments (x86) and stores its full return value (RAX, or EDX:EAX) where it can be read back.  Each call runs on a new
	 *	thread created in the target with CreateRemoteThread(), and the caller waits for it with a time limit.  A call that does
	 *	not finish in time is never abandoned: its memory stays allocated, and no further calls are made until its thread ends.
	 *
	 * The target may be 64-bit or 32-bit when MHS X is 64-bit, and must be 32-bit when MHS X is 32-bit.
	 **/
	class CRemoteCall {
	public :
		CRemoteCall() {}
		~CRemoteCall();


		// == Enumerations.
		/** The kinds of arguments. */
		enum MX_ARG_TYPE : uint8_t {
			MX_AT_U32,													/**< A 32-bit integer. */
			MX_AT_U64,													/**< A 64-bit integer (two stack slots on x86). */
			MX_AT_PTR,													/**< A pointer in the target process (the target's pointer width). */
		};

		/** The results of a call. */
		enum MX_STATUS : uint8_t {
			MX_S_OK,													/**< The function was called and returned. */
			MX_S_FAILED,												/**< The function could not be called. */
			MX_S_TIMEOUT,												/**< The function did not return in time.  Its thread may still be running. */
			MX_S_BUSY,													/**< A previous call that timed out is still running, so nothing was called. */
			MX_S_EXITED,												/**< The target process has exited. */
		};

		/** Sizes and offsets of the remote memory. */
		enum MX_SIZES : uint32_t {
			MX_PARAM_SIZE												= 0x100,				/**< The size of the parameter block. */
			MX_SCRATCH_SIZE												= 0x1000,				/**< The size of the scratch area (outputs, strings). */
			MX_TRANSFER_SIZE											= 0x10000,				/**< The size of the transfer buffer. */
			MX_MAX_X86_DWORDS											= 16,					/**< The most dwords of arguments on x86. */
		};


		// == Types.
		/** One argument. */
		struct MX_ARG {
			MX_ARG_TYPE													atType = MX_AT_U32;		/**< The kind of argument. */
			uint64_t													ui64Value = 0;			/**< The value. */
		};


		// == Functions.
		/**
		 * Opens a process and prepares the stub and the remote memory.
		 *
		 * \param _dwPid The ID of the process.
		 * \param _swsError Receives the reason on failure.
		 * \return Returns true if calls can be made.
		 **/
		bool															Open( DWORD _dwPid, CSecureWString &_swsError );

		/**
		 * Releases the remote memory (unless a call might still be using it) and closes the process.
		 **/
		void															Close();

		/**
		 * Determines whether calls can be made.
		 *
		 * \return Returns true if Open() succeeded and Close() has not been called.
		 **/
		bool															IsOpen() const { return m_hProcess.Valid() && m_ui64Code != 0; }

		/**
		 * Determines whether the target process has exited.
		 *
		 * \return Returns true if the target has exited (or is not open).
		 **/
		bool															Exited() const;

		/**
		 * Determines whether a call that timed out is still running.
		 *
		 * \return Returns true if a timed-out call has not finished.
		 **/
		bool															Busy();

		/**
		 * Gets the target's pointer size.
		 *
		 * \return Returns 4 or 8.
		 **/
		uint32_t														PointerSize() const { return m_bTarget32 ? 4 : 8; }

		/**
		 * Gets the process ID.
		 *
		 * \return Returns the ID of the target process.
		 **/
		DWORD															ProcessId() const { return m_dwPid; }

		/**
		 * Gets the process handle.
		 *
		 * \return Returns the handle of the target process.
		 **/
		HANDLE															Process() const { return m_hProcess.hHandle; }

		/**
		 * Gets the remote scratch area (MX_SCRATCH_SIZE bytes) for outputs and strings.
		 *
		 * \return Returns the address of the scratch area in the target.
		 **/
		uint64_t														Scratch() const { return m_ui64Data + MX_PARAM_SIZE; }

		/**
		 * Gets the remote transfer buffer (MX_TRANSFER_SIZE bytes).
		 *
		 * \return Returns the address of the transfer buffer in the target.
		 **/
		uint64_t														Transfer() const { return m_ui64Data + MX_PARAM_SIZE + MX_SCRATCH_SIZE; }

		/**
		 * Calls a function in the target.
		 *
		 * \param _ui64Func The address of the function in the target.
		 * \param _paArgs The arguments.
		 * \param _sArgs The number of arguments (at most 4).
		 * \param _ui64Ret Receives the return value (RAX on x64, EDX:EAX on x86).  Narrow it according to the function's return type.
		 * \param _dwTimeout The longest time to wait, in milliseconds.
		 * \return Returns the result of the call.
		 **/
		MX_STATUS														Call( uint64_t _ui64Func, const MX_ARG * _paArgs, size_t _sArgs, uint64_t &_ui64Ret, DWORD _dwTimeout );

		/**
		 * Reads memory of the target.
		 *
		 * \param _ui64Addr The address in the target.
		 * \param _pvDst The buffer that receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool															Read( uint64_t _ui64Addr, void * _pvDst, size_t _sSize ) const;

		/**
		 * Writes memory of the target.
		 *
		 * \param _ui64Addr The address in the target.
		 * \param _pvSrc The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if every byte was written.
		 **/
		bool															Write( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize );

		/**
		 * Gets the machine code of the x64 stub.
		 *
		 * \param _sSize Receives the size of the code.
		 * \return Returns the code.
		 **/
		static const uint8_t *											StubX64( size_t &_sSize );

		/**
		 * Gets the machine code of the x86 stub.
		 *
		 * \param _sSize Receives the size of the code.
		 * \return Returns the code.
		 **/
		static const uint8_t *											StubX86( size_t &_sSize );


	protected :
		// == Members.
		/** The target process. */
		lsw::LSW_HANDLE													m_hProcess;
		/** The thread of a call that timed out and may still be running. */
		lsw::LSW_HANDLE													m_hPending;
		/** The ID of the target process. */
		DWORD															m_dwPid = 0;
		/** True if the target is 32-bit. */
		bool															m_bTarget32 = false;
		/** True if the remote memory must never be freed (a call may still be using it). */
		bool															m_bAbandoned = false;
		/** The stub in the target. */
		uint64_t														m_ui64Code = 0;
		/** The parameter block, scratch area, and transfer buffer in the target. */
		uint64_t														m_ui64Data = 0;


		// == Functions.
		/**
		 * Frees the remote memory, if nothing could still be using it.
		 **/
		void															FreeRemote();
	};

}	// namespace mx
