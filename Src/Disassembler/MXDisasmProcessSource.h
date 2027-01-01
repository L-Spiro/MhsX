#pragma once

#include "../Emulator/MXEmulatorSession.h"
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmBankMap.h"
#include "MXDisasmNativeSource.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <map>
#include <vector>


namespace mx {

	class CProcess;

	/**
	 * Class CDisasmProcessSource
	 * \brief The emulated memory of a process (an emulator that exports the MHS X emulator API).
	 *
	 * Each viewable region is a space.  The regions guest processors fetch from hold code for their instruction sets.  The process is
	 *	not owned and must outlive the source.
	 *
	 * When the emulator describes its mappings (QueryEmulatedMemory()), each address of a code space that has a simple backing (such as
	 *	the PRG-ROM bank a NES mapper switched in) reports the mapping as its bank, so what the user attaches to banked code follows the
	 *	code.  Each storage region seen behind a code space, if it holds more than one window's worth of banks, also becomes a space of
	 *	its own (a bank view): it shows any one bank, whether mapped in or not, at the addresses it was last seen at.
	 **/
	class CDisasmProcessSource : public CDisasmSource {
	public :
		CDisasmProcessSource( CProcess * _ppProcess );


		// == Enumerations.
		/** Limits. */
		enum MX_LIMITS : uint32_t {
			MX_L_MAX_VIEWS													= 16,					/**< The most bank views. */
			MX_L_MAX_BANKS													= 0x10000,				/**< The most banks of a bank view. */
			MX_L_QUICK_SIZE													= 0x1000000,			/**< The largest code region disassembled without asking first (16 MiB). */
		};


		// == Types.
		/** A bank view: one bank of a storage region shown at the addresses of the code space it is mapped into. */
		struct MX_VIEW {
			uint32_t														ui32BusRegion = 0;										/**< The region of the code space. */
			uint32_t														ui32Backing = 0;										/**< The storage region. */
			uint64_t														ui64First = 0;											/**< The first address the storage was seen at. */
			uint64_t														ui64Last = 0;											/**< The last address the storage was seen at. */
			uint32_t														ui32Bank = 0;											/**< The bank shown. */
		};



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
		 * Gets the number of banks that can be selected in a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the number of banks of a bank view (1 for other spaces).
		 **/
		virtual uint32_t													Banks( size_t _sSpace ) const override;

		/**
		 * Gets the selected bank of a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the bank shown by a bank view (0 for other spaces).
		 **/
		virtual uint32_t													Bank( size_t _sSpace ) const override;

		/**
		 * Selects the bank shown by a bank view.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank.
		 * \return Returns true if the bank was selected.
		 **/
		virtual bool														SetBank( size_t _sSpace, uint32_t _ui32Bank ) override;

		/**
		 * Gets the bank (mapping) seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \return Returns the bank, or MX_SV_NO_BANK if the address has no simple backing.
		 **/
		virtual uint32_t													BankAt( size_t _sSpace, uint64_t _ui64Address ) const override;

		/**
		 * Describes the bank seen at an address for the user (such as "PRG-ROM bank 05").
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \param _swsText Receives the text.
		 * \return Returns false if the address has no simple backing.
		 **/
		virtual bool														BankText( size_t _sSpace, uint64_t _ui64Address, CSecureWString &_swsText ) const override;

		/**
		 * Gets a counter that changes whenever what is mapped into the code spaces changes.
		 *
		 * \return Returns an opaque value compared only for equality.
		 **/
		virtual uint64_t													MappingRevision() const override { return m_ui64MapRevision; }

		/**
		 * Gets the segments of a space: what is mapped where (when the emulator describes its mappings), the window of a bank view,
		 *	or the whole space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSegments Receives the segments.
		 **/
		virtual void														Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const override;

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

		/**
		 * Determines whether the disassembler recognizes any of an emulator's processors, and whether disassembling what they run is
		 *	quick: every recognized processor is an 8- or 16-bit CPU (up to the 68000) fetching from a region of at most
		 *	MX_L_QUICK_SIZE bytes.
		 *
		 * \param _vProcessors The processors.
		 * \param _vRegions The regions.
		 * \param _bQuick Receives true if disassembling is quick.
		 * \param _ui64CodeSize Receives the total size of the regions the recognized processors fetch from.
		 * \return Returns true if at least one processor is recognized and fetches from a region that can be viewed.
		 **/
		static bool															Recognized( const std::vector<CEmulatorSession::MX_PROCESSOR> &_vProcessors, const std::vector<CEmulatorSession::MX_REGION> &_vRegions,
			bool &_bQuick, uint64_t &_ui64CodeSize );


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
		/** The regions the spaces were made from. */
		std::vector<CEmulatorSession::MX_REGION>							m_vRegions;
		/** What is mapped into each code space, by the region of the space. */
		std::map<uint32_t, CDisasmBankMap>									m_mMaps;
		/** The bank views, in the order of their spaces (after the m_sBaseSpaces spaces made from regions). */
		std::vector<MX_VIEW>												m_vViews;
		/** The number of spaces made from regions (the bank views follow). */
		size_t																m_sBaseSpaces = 0;
		/** The counter returned by MappingRevision(). */
		uint64_t															m_ui64MapRevision = 1;
		/** The emulator's map generation when the mappings were last read. */
		uint64_t															m_ui64Generation = 0;
		/** True if m_ui64Generation is valid. */
		bool																m_bHaveGeneration = false;


		// == Functions.
		/**
		 * Reads what is mapped into the code spaces if it may have changed, and makes a bank view for each storage region newly seen
		 *	behind one.
		 **/
		void																UpdateMaps();

		/**
		 * Asks the emulator what is mapped into a space.
		 *
		 * \param _sSpace The space.
		 * \param _vSpans Receives the spans, sorted by address.
		 * \return Returns false if the emulator does not describe its mappings.
		 **/
		bool																QuerySpans( const MX_SPACE &_sSpace, std::vector<CDisasmBankMap::MX_SPAN> &_vSpans ) const;

		/**
		 * Makes the space of a bank view.
		 *
		 * \param _vView The view.
		 * \param _sSpace Receives the space.
		 * \return Returns false if the bus space or the backing region is gone.
		 **/
		bool																MakeViewSpace( const MX_VIEW &_vView, MX_SPACE &_sSpace ) const;

		/**
		 * Gets the bank view of a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the view, or nullptr if the space is not a bank view.
		 **/
		const MX_VIEW *														View( size_t _sSpace ) const { return (_sSpace >= m_sBaseSpaces && _sSpace - m_sBaseSpaces < m_vViews.size()) ? &m_vViews[_sSpace-m_sBaseSpaces] : nullptr; }

		/**
		 * Gets the window of a bank view: the size of a bank and the addresses the selected bank is shown at.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Start Receives the first address of the window.
		 * \param _ui64Size Receives the size of a bank.
		 * \return Returns false if the space is not a bank view or its bank size is not known.
		 **/
		bool																ViewWindow( size_t _sSpace, uint64_t &_ui64Start, uint64_t &_ui64Size ) const;

		/**
		 * Gets the map of a space.
		 *
		 * \param _ui32Region The region of the space.
		 * \return Returns the map of a code space made from a region, or nullptr.
		 **/
		const CDisasmBankMap *												Map( uint32_t _ui32Region ) const;

		/**
		 * Gets the name of a region.
		 *
		 * \param _ui32Region The region.
		 * \return Returns the name, or a general name.
		 **/
		CSecureWString														RegionName( uint32_t _ui32Region ) const;

		/**
		 * Appends a number in hexadecimal.
		 *
		 * \param _swsDst The text to append to.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The fewest digits.
		 **/
		static void															AppendHex( CSecureWString &_swsDst, uint64_t _ui64Value, uint32_t _ui32Digits );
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
