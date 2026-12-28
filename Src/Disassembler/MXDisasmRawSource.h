#pragma once

#include "../MXMhsX.h"
#include "MXDisasmSource.h"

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
