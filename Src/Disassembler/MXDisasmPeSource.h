#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmPeImage.h"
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
	class CDisasmPeSource : public CDisasmSource, public CDisasmPeImage {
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
		const MX_HEADERS &													Info() const { return m_hHeaders; }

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
		 * Determines how the bytes of a space can be patched.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns MX_PT_FILE for the image.
		 **/
		virtual uint8_t														PatchTarget( size_t _sSpace ) const override { return (_sSpace == 0 && !m_vFile.empty()) ? uint8_t( MX_PT_FILE ) : uint8_t( MX_PT_NONE ); }

		/**
		 * Changes bytes of the copy of the file.
		 *
		 * \param _ui64Offset The offset of the first byte in the file.
		 * \param _pui8Src The new bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes changed from the start.
		 **/
		virtual size_t														PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) override;

		/**
		 * Gets the copy of the file, with the changes PatchFile() made.
		 *
		 * \return Returns the file.
		 **/
		virtual const std::vector<uint8_t> *								FileImage() const override { return m_vFile.empty() ? nullptr : &m_vFile; }

		/**
		 * Gets the address at which a byte of the file is seen.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Offset The offset in the file.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if a section maps the byte.
		 **/
		virtual bool														AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const override {
			if ( _sSpace != 0 ) { return false; }
			for ( const auto & sSec : m_vSections ) {
				if ( _ui64Offset >= sSec.ui32FileOffset && _ui64Offset - sSec.ui32FileOffset < sSec.ui32FileSize ) {
					_ui64Address = m_hHeaders.ui64ImageBase + sSec.ui32Rva + (_ui64Offset - sSec.ui32FileOffset);
					return true;
				}
			}
			return false;
		}

		/**
		 * Determines whether the loader changes any byte of a range when it loads the image somewhere else (base relocations).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if a relocation touches the range.
		 **/
		virtual bool														Relocated( size_t _sSpace, uint64_t _ui64Address, size_t _sSize ) const override;

		/**
		 * Recomputes the checksum in the optional header of a PE file, if the file has one (a checksum of 0 is left alone).
		 *
		 * \param _vFile The file.
		 * \return Returns true if the checksum was updated.
		 **/
		static bool															UpdateChecksum( std::vector<uint8_t> &_vFile );

		/**
		 * Gets the names the file gives (the entry point, exports, imports, TLS callbacks, and the functions of the exception directory).
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void														Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const override;

		/**
		 * Gets the segments of the image: its headers and its sections.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSegments Receives the segments, sorted by address.
		 **/
		virtual void														Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const override;

		/**
		 * Gets what the image imports.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vImports Receives the imports, sorted by the address of their slots.
		 **/
		virtual void														Imports( size_t _sSpace, std::vector<MX_IMPORT_INFO> &_vImports ) const override;

		/**
		 * Gets what the image exports.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vExports Receives the exports, sorted by address.
		 **/
		virtual void														Exports( size_t _sSpace, std::vector<MX_EXPORT_INFO> &_vExports ) const override;


	protected :
		// == Members.
		/** The file. */
		std::vector<uint8_t>												m_vFile;
		/** The display name. */
		CSecureWString														m_swsName;
		/** What the headers say. */
		MX_HEADERS															m_hHeaders;
		/** The sections, sorted by address. */
		std::vector<MX_SECTION>												m_vSections;
		/** The symbols. */
		std::vector<MX_SYMBOL>												m_vSymbols;
		/** The import slots. */
		std::vector<CDisasmPeImage::MX_IMPORT>								m_vImports;
		/** The base relocations, sorted: the RVA in the high bits and the size in the low 8 bits. */
		std::vector<uint64_t>												m_vRelocations;
		/** The exports. */
		std::vector<CDisasmPeImage::MX_EXPORT>								m_vExports;


		// == Functions.
		/**
		 * Reads bytes at an address relative to the image base.
		 *
		 * \param _ui64Rva The relative address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes read from the start.
		 **/
		virtual size_t														ReadRva( uint64_t _ui64Rva, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Reads a little-endian value from the file.
		 *
		 * \param _sOffset The offset in the file.
		 * \param _ui32Bytes The size (1 to 8).
		 * \return Returns the value (0 past the end of the file).
		 **/
		uint64_t															FileValue( size_t _sOffset, uint32_t _ui32Bytes ) const;
	};

}	// namespace mx
