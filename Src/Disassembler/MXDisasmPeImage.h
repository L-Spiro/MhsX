#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmPeImage
	 * \brief Reads a PE image as the Windows loader maps it (sections at their relative addresses): its headers, exports, imports, TLS
	 *	callbacks, and the functions of its exception directory.
	 *
	 * A derived class supplies the bytes (from a file mapped by hand, or from the memory of a process).  Every offset, size, and count
	 *	read from the image is checked before it is used.
	 **/
	class CDisasmPeImage {
	public :
		virtual ~CDisasmPeImage() {}


		// == Enumerations.
		/** Machines (IMAGE_FILE_HEADER::Machine). */
		enum MX_MACHINES : uint16_t {
			MX_M_I386														= 0x014C,				/**< x86 (32-bit). */
			MX_M_AMD64														= 0x8664,				/**< x86-64. */
		};

		/** Limits. */
		enum MX_PE_LIMITS : uint32_t {
			MX_PL_MAX_SECTIONS												= 96,					/**< The most sections read. */
			MX_PL_MAX_IMAGE													= 0x40000000,			/**< The largest image. */
			MX_PL_MAX_SYMBOLS												= 0x100000,				/**< The most symbols of each kind read. */
			MX_PL_MAX_NAME													= 512,					/**< The longest name read. */
			MX_PL_MAX_MODULES												= 4096,					/**< The most modules an import table names. */
		};


		// == Types.
		/** A section as mapped. */
		struct MX_IMAGE_SECTION {
			CSecureWString													swsName;												/**< The name. */
			uint32_t														ui32Rva = 0;											/**< The address relative to the image base. */
			uint32_t														ui32Size = 0;											/**< The size mapped. */
			uint32_t														ui32Characteristics = 0;								/**< IMAGE_SCN_* flags. */
		};

		/** What the headers say. */
		struct MX_HEADERS {
			uint64_t														ui64ImageBase = 0;										/**< The preferred base address. */
			uint32_t														ui32SizeOfImage = 0;									/**< The size of the image (as mapped). */
			uint32_t														ui32SizeOfHeaders = 0;									/**< The size of the headers. */
			uint32_t														ui32EntryRva = 0;										/**< The entry point (0 if none). */
			uint32_t														ui32TimeDateStamp = 0;									/**< When it was linked. */
			uint32_t														ui32SectionAlignment = 0x1000;							/**< The section alignment. */
			uint32_t														ui32FileAlignment = 0x200;								/**< The file alignment. */
			uint32_t														ui32Directories[16][2] = {};							/**< The data directories (RVA and size). */
			uint16_t														ui16Machine = 0;										/**< MX_MACHINES. */
			uint16_t														ui16Characteristics = 0;								/**< IMAGE_FILE_* flags. */
			uint16_t														ui16Subsystem = 0;										/**< The subsystem. */
			uint16_t														ui16DllCharacteristics = 0;								/**< IMAGE_DLLCHARACTERISTICS_* flags. */
			bool															b64 = false;											/**< True for PE32+ (64-bit). */
			std::vector<MX_IMAGE_SECTION>									vSections;												/**< The sections, sorted by address. */


			// == Functions.
			/**
			 * Determines whether the image is a DLL.
			 *
			 * \return Returns true if IMAGE_FILE_DLL is set.
			 **/
			bool															Dll() const { return (ui16Characteristics & 0x2000) != 0; }

			/**
			 * Gets the size of a pointer of the image.
			 *
			 * \return Returns 4 or 8.
			 **/
			uint32_t														PointerBytes() const { return b64 ? 8 : 4; }
		};

		/** An export. */
		struct MX_EXPORT {
			CSecureWString													swsName;												/**< The name (empty if exported only by ordinal). */
			uint64_t														ui64Rva = 0;											/**< The address relative to the image base. */
			uint32_t														ui32Ordinal = 0;										/**< The ordinal. */
		};

		/** An import slot. */
		struct MX_IMPORT {
			CSecureWString													swsModule;												/**< The name of the module it is imported from. */
			CSecureWString													swsName;												/**< The name (empty if imported by ordinal, or unknown). */
			uint64_t														ui64SlotRva = 0;										/**< The address of the slot, relative to the image base. */
			uint32_t														ui32Ordinal = 0;										/**< The ordinal (if bByOrdinal). */
			bool															bByOrdinal = false;										/**< True if imported by ordinal. */
		};


		// == Functions.
		/**
		 * Reads bytes at an address relative to the image base.
		 *
		 * \param _ui64Rva The relative address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes read from the start.
		 **/
		virtual size_t														ReadRva( uint64_t _ui64Rva, uint8_t * _pui8Dst, size_t _sSize ) const = 0;

		/**
		 * Determines whether the image was loaded by Windows (so its import slots hold addresses rather than the RVAs of names).
		 *
		 * \return Returns true for an image in the memory of a process.
		 **/
		virtual bool														Loaded() const { return false; }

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
		 * Reads the headers of the mapped image (at relative address 0).
		 *
		 * \param _hHeaders Receives the headers.
		 * \return Returns true if the headers are those of a supported x86 or x86-64 image.
		 **/
		bool																ReadHeaders( MX_HEADERS &_hHeaders ) const;

		/**
		 * Reads the exports (forwarders are left out).
		 *
		 * \param _hHeaders The headers.
		 * \param _vExports Receives the exports.
		 **/
		void																Exports( const MX_HEADERS &_hHeaders, std::vector<MX_EXPORT> &_vExports ) const;

		/**
		 * Reads the import slots and the delay-load import slots.
		 *
		 * \param _hHeaders The headers.
		 * \param _vImports Receives the import slots.
		 **/
		void																Imports( const MX_HEADERS &_hHeaders, std::vector<MX_IMPORT> &_vImports ) const;

		/**
		 * Reads the TLS callbacks.
		 *
		 * \param _hHeaders The headers.
		 * \param _vRvas Receives the addresses of the callbacks, relative to the image base.
		 **/
		void																TlsCallbacks( const MX_HEADERS &_hHeaders, std::vector<uint64_t> &_vRvas ) const;

		/**
		 * Reads the starts of the functions of the exception directory (64-bit), leaving out entries that continue another function
		 *	(chained unwind information).
		 *
		 * \param _hHeaders The headers.
		 * \param _vRvas Receives the addresses of the functions, relative to the image base.
		 **/
		void																ExceptionFunctions( const MX_HEADERS &_hHeaders, std::vector<uint64_t> &_vRvas ) const;

		/**
		 * Makes the symbols of the image: the entry point (start or DllEntryPoint), exports, import slots (__imp_Name), TLS callbacks,
		 *	and the functions of the exception directory.
		 *
		 * \param _hHeaders The headers.
		 * \param _ui64Base The address at which the image is (or would be) loaded.
		 * \param _vSymbols Receives the symbols.
		 * \param _pvImports If not nullptr, receives the import slots.
		 * \param _pvExports If not nullptr, receives the exports.
		 **/
		void																Symbols( const MX_HEADERS &_hHeaders, uint64_t _ui64Base, std::vector<CDisasmSource::MX_SYMBOL> &_vSymbols,
			std::vector<MX_IMPORT> * _pvImports = nullptr, std::vector<MX_EXPORT> * _pvExports = nullptr ) const;

		/**
		 * Determines whether an address relative to the image base is in an executable section.
		 *
		 * \param _hHeaders The headers.
		 * \param _ui64Rva The relative address.
		 * \return Returns true if the section is executable (or holds code).
		 **/
		static bool															IsExecutable( const MX_HEADERS &_hHeaders, uint64_t _ui64Rva );

		/**
		 * Determines whether an MSVC decorated name names data (a vftable, vbtable, RTTI descriptor, string literal, or variable).
		 *
		 * \param _swsName The name.
		 * \return Returns true if the name is decorated and names data.
		 **/
		static bool															MangledData( const CSecureWString &_swsName );

		/**
		 * Makes the name of an import slot (__imp_Name, or __imp_Module_Ordinal).
		 *
		 * \param _iImport The import slot.
		 * \return Returns the name, or an empty string if the slot has no name and no ordinal.
		 **/
		static CSecureWString												ImportName( const MX_IMPORT &_iImport );

		/**
		 * Gets the name of a module without its extension (KERNEL32 for KERNEL32.dll).
		 *
		 * \param _swsModule The name of the module.
		 * \return Returns the name without the extension.
		 **/
		static CSecureWString												ModuleBaseName( const CSecureWString &_swsModule );

		/**
		 * Converts the IMAGE_SCN_* characteristics of a section to CDisasmSource::MX_SEGMENT_FLAGS.
		 *
		 * \param _ui32Characteristics The characteristics.
		 * \return Returns the flags.
		 **/
		static uint32_t														SegmentFlags( uint32_t _ui32Characteristics );

		/**
		 * Makes the segments of an image from its headers (the headers, then each section).
		 *
		 * \param _hHeaders The headers.
		 * \param _ui64Base The address at which the image is seen.
		 * \param _vSegments Receives the segments, sorted by address.
		 **/
		static void															SectionSegments( const MX_HEADERS &_hHeaders, uint64_t _ui64Base, std::vector<CDisasmSource::MX_SEGMENT> &_vSegments );

		/**
		 * Converts import slots to CDisasmSource::MX_IMPORT_INFO.
		 *
		 * \param _vImports The import slots.
		 * \param _ui64Base The address at which the image is seen.
		 * \param _vInfo Receives the imports, sorted by the address of their slots.
		 **/
		static void															ImportInfo( const std::vector<MX_IMPORT> &_vImports, uint64_t _ui64Base, std::vector<CDisasmSource::MX_IMPORT_INFO> &_vInfo );

		/**
		 * Converts exports to CDisasmSource::MX_EXPORT_INFO.
		 *
		 * \param _hHeaders The headers.
		 * \param _vExports The exports.
		 * \param _ui64Base The address at which the image is seen.
		 * \param _vInfo Receives the exports, sorted by address.
		 **/
		static void															ExportInfo( const MX_HEADERS &_hHeaders, const std::vector<MX_EXPORT> &_vExports, uint64_t _ui64Base, std::vector<CDisasmSource::MX_EXPORT_INFO> &_vInfo );
	};

}	// namespace mx
