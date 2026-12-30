#pragma once

#include "../Emulator/MXEmulatorSession.h"
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmNativeSource.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <vector>


namespace mx {

	class CProcess;

	/**
	 * Class CDisasmProcessSource
	 * \brief The emulated memory of a process (an emulator that exports the MHS X emulator API).
	 *
	 * Each viewable region is a space.  The regions guest processors fetch from hold code for their instruction sets.  The process is
	 *	not owned and must outlive the source.
	 **/
	class CDisasmProcessSource : public CDisasmSource {
	public :
		CDisasmProcessSource( CProcess * _ppProcess );


		// == Functions.
		/**
		 * Gets the number of address spaces.
		 *
		 * \return Returns the number of viewable emulated regions.
		 **/
		virtual size_t														Spaces() const override { return m_vSpaces.size(); }

		/**
		 * Gets an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _sSpaceInfo Receives the space.
		 * \return Returns false if _sSpace is invalid.
		 **/
		virtual bool														Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes from an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes to read.
		 * \return Returns the number of bytes read from the start of the request.
		 **/
		virtual size_t														Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Determines how the bytes of a space can be patched.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns MX_PT_MEMORY if the emulator lets its memory be written.
		 **/
		virtual uint8_t														PatchTarget( size_t _sSpace ) const override;

		/**
		 * Writes emulated memory.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address of the first byte.
		 * \param _pui8Src The new bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes written from the start.
		 **/
		virtual size_t														WriteMemory( size_t _sSpace, uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) override;

		/**
		 * Gets the display name of the source.
		 *
		 * \return Returns the name of the first processor, or a general name.
		 **/
		virtual CSecureWString												Name() const override { return m_swsName; }

		/**
		 * Determines whether the bytes can change while viewed.
		 *
		 * \return Returns true.
		 **/
		virtual bool														Live() const override { return true; }

		/**
		 * Updates the spaces if the emulator's memory layout changed.
		 *
		 * \return Returns true if the spaces changed.
		 **/
		virtual bool														Refresh() override;

		/**
		 * Gets the number of processors whose registers can be read.
		 *
		 * \return Returns the number of processors.
		 **/
		virtual uint32_t													Processors() const override { return uint32_t( m_vProcessors.size() ); }

		/**
		 * Gets the space a processor sees.
		 *
		 * \param _ui32Processor The processor.
		 * \return Returns the index of the space, or SIZE_MAX if it is not known.
		 **/
		virtual size_t														ProcessorSpace( uint32_t _ui32Processor ) const override;

		/**
		 * Reads a register of a processor.
		 *
		 * \param _ui32Processor The processor.
		 * \param _pcName The name of the register.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the register was read.
		 **/
		virtual bool														ReadRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value ) const override;

		/**
		 * Gets the instruction a processor is executing (QueryEmulatedInstruction()).
		 *
		 * \param _ui32Processor The processor.
		 * \param _iInstruction Receives the description.
		 * \return Returns true if the emulator described the instruction.
		 **/
		virtual bool														QueryInstruction( uint32_t _ui32Processor, MX_INSTRUCTION &_iInstruction ) const override;

		/**
		 * Determines whether the process is still in emulation mode.
		 *
		 * \return Returns true if emulated memory can be read.
		 **/
		bool																Attached() const;

		/**
		 * Determines the instruction set of a processor from its type and name.
		 *
		 * \param _pProcessor The processor.
		 * \return Returns an MX_DIS_ARCHITECTURE value, or MX_DA_UNKNOWN.
		 **/
		static uint32_t														ArchitectureOf( const CEmulatorSession::MX_PROCESSOR &_pProcessor );

		/**
		 * Determines the ARM model of a processor from its type.
		 *
		 * \param _pProcessor The processor.
		 * \return Returns a CDisasmArm::MX_MODELS value, or UINT32_MAX if the processor is not an ARM.
		 **/
		static uint32_t														ModelOf( const CEmulatorSession::MX_PROCESSOR &_pProcessor );


	protected :
		// == Members.
		/** The process. */
		CProcess *															m_ppProcess;
		/** The spaces. */
		std::vector<MX_SPACE>												m_vSpaces;
		/** The processors. */
		std::vector<CEmulatorSession::MX_PROCESSOR>							m_vProcessors;
		/** The layout the spaces were made from. */
		uint64_t															m_ui64Layout = 0;
		/** True once the spaces have been made. */
		bool																m_bHaveLayout = false;
		/** The display name. */
		CSecureWString														m_swsName;
	};


	/**
	 * Class CDisasmMhsProcessAccess
	 * \brief Gives CDisasmNativeSource the process MHS X is attached to.
	 **/
	class CDisasmMhsProcessAccess : public CDisasmNativeSource::CAccess {
	public :
		CDisasmMhsProcessAccess( CProcess * _ppProcess ) :
			m_ppProcess( _ppProcess ) {
		}


		// == Functions.
		/**
		 * Determines whether the process can still be read.
		 *
		 * \return Returns true if a process is open for reading and is not viewed through an emulator.
		 **/
		virtual bool														Attached() const override;

		/**
		 * Gets the ID of the process.
		 *
		 * \return Returns the ID.
		 **/
		virtual uint32_t													ProcessId() const override;

		/**
		 * Determines whether the process is 32-bit.
		 *
		 * \return Returns true for a 32-bit process.
		 **/
		virtual bool														Is32Bit() const override;

		/**
		 * Gets the name of the process (its file name).
		 *
		 * \return Returns the name.
		 **/
		virtual CSecureWString												Name() const override;

		/**
		 * Gets the address of the main module (the EXE).
		 *
		 * \return Returns the address, or 0 if it is not known.
		 **/
		virtual uint64_t													MainModuleBase() const override;

		/**
		 * Lists the loaded modules.
		 *
		 * \param _vModules Receives the modules.
		 * \return Returns false if the modules could not be listed.
		 **/
		virtual bool														Modules( std::vector<CDisasmNativeSource::MX_MODULE> &_vModules ) const override;

		/**
		 * Reads memory.
		 *
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes read from the start (fewer at the first page that cannot be read).
		 **/
		virtual size_t														Read( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Determines whether memory can be written.
		 *
		 * \return Returns true if the process was opened for writing.
		 **/
		virtual bool														Writable() const override;

		/**
		 * Writes memory, making read-only pages writable for the moment.
		 *
		 * \param _ui64Address The first address.
		 * \param _pui8Src The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes written from the start.
		 **/
		virtual size_t														Write( uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) override;


	protected :
		// == Members.
		/** The process. */
		CProcess *															m_ppProcess;
	};

}	// namespace mx
