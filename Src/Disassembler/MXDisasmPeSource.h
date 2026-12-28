#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmPeSource
	 * \brief A Windows executable (EXE, DLL, SYS, and so on, 32-bit or 64-bit x86) mapped the way the loader maps it, with its entry
	 *	point, exports, imports, TLS callbacks, and (64-bit) the functions of its exception directory.
	 *
	 * The file is parsed here rather than with the PE Works classes so that the disassembler can be built and tested on its own.
	 *	Every offset, size, and count read from the file is checked before it is used.
	 **/
	class CDisasmPeSource : public CDisasmSource {
	public :
		CDisasmPeSource();
		virtual ~CDisasmPeSource();


		// == Enumerations.
		/** Results of Load(). */
		enum MX_LOAD_RESULTS : uint32_t {
			MX_LR_OK,																				/**< Loaded. */
			MX_LR_TOO_SMALL,																		/**< The file is too small to be an executable. */
			MX_LR_NOT_PE,																			/**< The file is not a PE file (no MZ and PE signatures). */
			MX_LR_BAD_HEADERS,																		/**< The headers are damaged. */
			MX_LR_UNSUPPORTED_MACHINE,																/**< The file is for a processor that cannot be disassembled. */
			MX_LR_OUT_OF_MEMORY,																	/**< Memory ran out. */
		};

		/** Machines (IMAGE_FILE_HEADER::Machine). */
		enum MX_MACHINES : uint16_t {
			MX_M_I386														= 0x014C,				/**< x86 (32-bit). */
			MX_M_AMD64														= 0x8664,				/**< x86-64. */
		};

		/** Limits. */
		enum MX_PE_LIMITS : uint32_t {
			MX_PL_MAX_SECTIONS												= 96,					/**< The most sections read. */
			MX_PL_MAX_IMAGE													= 0x40000000,			/**< The largest image mapped. */
			MX_PL_MAX_SYMBOLS												= 0x100000,				/**< The most symbols of each kind read. */
			MX_PL_MAX_NAME													= 512,					/**< The longest name read. */
		};


		// == Types.
		/** A section. */
		struct MX_SECTION {
			CSecureWString													swsName;												/**< The name. */
			uint32_t														ui32Rva = 0;											/**< The address relative to the image base. */
			uint32_t														ui32MappedSize = 0;										/**< The size mapped (the virtual size rounded up to the section alignment). */
			uint32_t														ui32FileOffset = 0;										/**< The offset of its bytes in the file. */
			uint32_t														ui32FileSize = 0;										/**< The number of its bytes that come from the file (the rest are 0). */
			uint32_t														ui32Characteristics = 0;								/**< IMAGE_SCN_* flags. */
		};

		/** What the headers say. */
		struct MX_INFO {
			uint64_t														ui64ImageBase = 0;										/**< The preferred base address. */
			uint32_t														ui32SizeOfImage = 0;									/**< The size of the image (as mapped). */
			uint32_t														ui32SizeOfHeaders = 0;									/**< The size of the headers. */
			uint32_t														ui32EntryRva = 0;										/**< The entry point (0 if none). */
			uint32_t														ui32TimeDateStamp = 0;									/**< When it was linked. */
			uint32_t														ui32SectionAlignment = 0x1000;							/**< The section alignment. */
			uint16_t														ui16Machine = 0;										/**< MX_MACHINES. */
			uint16_t														ui16Characteristics = 0;								/**< IMAGE_FILE_* flags. */
			uint16_t														ui16Subsystem = 0;										/**< The subsystem. */
			uint16_t														ui16DllCharacteristics = 0;								/**< IMAGE_DLLCHARACTERISTICS_* flags. */
			bool															b64 = false;											/**< True for PE32+ (64-bit). */
		};


		// == Functions.
		/**
		 * Loads a PE file.
		 *
		 * \param _vFile The bytes of the file (moved into the source).
		 * \param _swsName The display name.
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t															Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName );

		/**
		 * Determines whether bytes look like a PE file.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if the bytes start with MZ and point to a PE signature.
		 **/
		static bool															IsPe( const uint8_t * _pui8Bytes, size_t _sSize );

		/**
		 * Gets what the headers say.
		 *
		 * \return Returns the header information.
		 **/
		const MX_INFO &														Info() const { return m_iInfo; }

		/**
		 * Gets the sections.
		 *
		 * \return Returns the sections, sorted by address.
		 **/
		const std::vector<MX_SECTION> &										Sections() const { return m_vSections; }

		/**
		 * Gets the number of address spaces.
		 *
		 * \return Returns 1 once loaded.
		 **/
		virtual size_t														Spaces() const override { return m_vFile.empty() ? 0 : 1; }

		/**
		 * Gets an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _sSpaceInfo Receives the space.
		 * \return Returns false if _sSpace is invalid.
		 **/
		virtual bool														Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes from the image.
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
		 * \return Returns the name.
		 **/
		virtual CSecureWString												Name() const override { return m_swsName; }

		/**
		 * Gets the offset in the file of the byte seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the byte comes from the file.
		 **/
		virtual bool														FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const override;

		/**
		 * Gets the names the file gives (the entry point, exports, imports, TLS callbacks, and the functions of the exception directory).
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void														Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const override;


	protected :
		// == Members.
		/** The file. */
		std::vector<uint8_t>												m_vFile;
		/** The display name. */
		CSecureWString														m_swsName;
		/** What the headers say. */
		MX_INFO																m_iInfo;
		/** The sections, sorted by address. */
		std::vector<MX_SECTION>												m_vSections;
		/** The data directories (RVA and size). */
		uint32_t															m_ui32Directories[16][2] = {};
		/** The symbols. */
		std::vector<MX_SYMBOL>												m_vSymbols;


		// == Functions.
		/**
		 * Reads bytes at an address relative to the image base.
		 *
		 * \param _ui64Rva The relative address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes read from the start.
		 **/
		size_t																ReadRva( uint64_t _ui64Rva, uint8_t * _pui8Dst, size_t _sSize ) const;

		/**
		 * Reads a little-endian value at an address relative to the image base.
		 *
		 * \param _ui64Rva The relative address.
		 * \param _ui32Bytes The size (1 to 8).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if every byte was read.
		 **/
		bool																ReadValue( uint64_t _ui64Rva, uint32_t _ui32Bytes, uint64_t &_ui64Value ) const;

		/**
		 * Reads a 0-terminated ASCII name at an address relative to the image base.
		 *
		 * \param _ui64Rva The relative address.
		 * \param _swsName Receives the name.
		 * \return Returns true if a name of printable characters was read.
		 **/
		bool																ReadName( uint64_t _ui64Rva, CSecureWString &_swsName ) const;

		/**
		 * Reads a little-endian value from the file.
		 *
		 * \param _sOffset The offset in the file.
		 * \param _ui32Bytes The size (1 to 8).
		 * \return Returns the value (0 past the end of the file).
		 **/
		uint64_t															FileValue( size_t _sOffset, uint32_t _ui32Bytes ) const;

		/**
		 * Determines whether an address relative to the image base is in an executable section.
		 *
		 * \param _ui64Rva The relative address.
		 * \return Returns true if the section is executable (or holds code).
		 **/
		bool																IsExecutable( uint64_t _ui64Rva ) const;

		/**
		 * Adds a symbol.
		 *
		 * \param _ui64Rva The address relative to the image base.
		 * \param _swsName The name.
		 * \param _ui8Kind The MX_SYMBOL_KINDS value.
		 **/
		void																AddSymbol( uint64_t _ui64Rva, const CSecureWString &_swsName, uint8_t _ui8Kind );

		/**
		 * Reads the exports.
		 **/
		void																ReadExports();

		/**
		 * Reads the imports and the delay-load imports.
		 **/
		void																ReadImports();

		/**
		 * Reads the TLS callbacks.
		 **/
		void																ReadTls();

		/**
		 * Reads the functions of the exception directory (64-bit).
		 **/
		void																ReadExceptions();
	};

}	// namespace mx
