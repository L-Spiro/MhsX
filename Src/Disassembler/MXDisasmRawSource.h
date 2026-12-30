#pragma once

#include "../MXMhsX.h"
#include "MXDisasmSource.h"

#include <algorithm>
#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmRawSource
	 * \brief A file of raw bytes (a ROM dump, a boot sector, a DOS .COM file, a firmware image) placed at an address and disassembled as the
	 *	instruction set chosen by the user.
	 **/
	class CDisasmRawSource : public CDisasmSource {
	public :
		// == Enumerations.
		/** Results of Load(). */
		enum MX_LOAD_RESULTS : uint32_t {
			MX_LR_OK,																				/**< Loaded. */
			MX_LR_EMPTY,																			/**< The offset is past the end of the file, or nothing is left to load. */
			MX_LR_BAD_ARCHITECTURE,																	/**< The instruction set cannot be disassembled. */
			MX_LR_DOES_NOT_FIT,																		/**< The bytes do not fit in the address space of the instruction set. */
			MX_LR_BAD_ENTRY,																		/**< The entry point is not among the loaded bytes. */
			MX_LR_OUT_OF_MEMORY,																	/**< Memory ran out. */
		};


		// == Types.
		/** Where and how to load the bytes. */
		struct MX_OPTIONS {
			uint64_t														ui64Base = 0;											/**< The address of the first byte loaded. */
			uint64_t														ui64Offset = 0;											/**< The offset in the file of the first byte loaded. */
			uint64_t														ui64Length = 0;											/**< The number of bytes to load (0 for the rest of the file). */
			uint64_t														ui64Entry = 0;											/**< The entry point (if bEntry). */
			uint32_t														ui32Architecture = MX_DA_X86_64;						/**< The instruction set (MX_DIS_ARCHITECTURE). */
			uint32_t														ui32Model = 0;											/**< The CPU model, numbered by the instruction set (CDisasmArm::MX_MODELS for ARM). */
			uint32_t														ui32Mode = 0;											/**< The MX_DIS_MODE of the code at the entry point (MX_DM_THUMB for ARM Thumb code). */
			bool															bEntry = false;											/**< ui64Entry is given (otherwise the entry is ui64Base, unless the bytes hold the CPU's vectors). */
		};


		// == Functions.
		/**
		 * Loads the bytes.
		 *
		 * \param _vFile The whole file (moved into the source).
		 * \param _swsName The display name.
		 * \param _oOptions Where and how to load the bytes.
		 * \return Returns an MX_LOAD_RESULTS code.
		 **/
		uint32_t															Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName, const MX_OPTIONS &_oOptions );

		/**
		 * Gets the number of address spaces.
		 *
		 * \return Returns 1 once loaded.
		 **/
		virtual size_t														Spaces() const override { return m_vBytes.empty() ? 0 : 1; }

		/**
		 * Gets an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _sSpaceInfo Receives the space.
		 * \return Returns false if _sSpace is invalid.
		 **/
		virtual bool														Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes from the address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes to read.
		 * \return Returns the number of bytes read from the start of the request.
		 **/
		virtual size_t														Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Gets the display name of the source.
		 *
		 * \return Returns the file name.
		 **/
		virtual CSecureWString												Name() const override { return m_swsName; }

		/**
		 * Gets the offset in the file of an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the address came from the file.
		 **/
		virtual bool														FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const override;

		/**
		 * Determines how the bytes of a space can be patched.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns MX_PT_FILE for the spaces of the file.
		 **/
		virtual uint8_t														PatchTarget( size_t _sSpace ) const override { return (_sSpace < Spaces() && !m_vBytes.empty()) ? uint8_t( MX_PT_FILE ) : uint8_t( MX_PT_NONE ); }

		/**
		 * Changes bytes of the copy of the file.
		 *
		 * \param _ui64Offset The offset of the first byte in the file.
		 * \param _pui8Src The new bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes changed from the start.
		 **/
		virtual size_t														PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) override {
			if ( !_pui8Src || _ui64Offset >= m_vBytes.size() ) { return 0; }
			const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_vBytes.size() - _ui64Offset ) );
			for ( size_t I = 0; I < sCount; ++I ) { m_vBytes[size_t( _ui64Offset )+I] = _pui8Src[I]; }
			return sCount;
		}

		/**
		 * Gets the copy of the file, with the changes PatchFile() made.
		 *
		 * \return Returns the file.
		 **/
		virtual const std::vector<uint8_t> *								FileImage() const override { return m_vBytes.empty() ? nullptr : &m_vBytes; }

		/**
		 * Gets the address at which a byte of the file is seen.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Offset The offset in the file.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the byte was loaded.
		 **/
		virtual bool														AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const override {
			if ( _sSpace != 0 || _ui64Offset < m_oOptions.ui64Offset || _ui64Offset - m_oOptions.ui64Offset >= m_oOptions.ui64Length ) { return false; }
			_ui64Address = m_oOptions.ui64Base + (_ui64Offset - m_oOptions.ui64Offset);
			return true;
		}

		/**
		 * Gets the symbols of an address space (the entry point).
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void														Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const override;

		/**
		 * Gets where and how the bytes were loaded.
		 *
		 * \return Returns the options.
		 **/
		const MX_OPTIONS &													Options() const { return m_oOptions; }

		/**
		 * Gets the size of the file.
		 *
		 * \return Returns the size of the whole file, in bytes.
		 **/
		uint64_t															FileSize() const { return m_ui64FileSize; }

		/**
		 * Gets the largest address of an instruction set plus one.
		 *
		 * \param _ui32Architecture The instruction set.
		 * \return Returns the size of the address space (0 for 2^64).
		 **/
		static uint64_t														AddressSpace( uint32_t _ui32Architecture );


	protected :
		// == Members.
		/** The bytes loaded. */
		std::vector<uint8_t>												m_vBytes;
		/** The display name. */
		CSecureWString														m_swsName;
		/** Where and how the bytes were loaded (ui64Length and ui64Entry are filled in). */
		MX_OPTIONS															m_oOptions;
		/** The size of the whole file. */
		uint64_t															m_ui64FileSize = 0;
		/** The entry point is named (it is not named when it was not given and the CPU's vectors are among the bytes). */
		bool																m_bStart = true;
	};

}	// namespace mx
