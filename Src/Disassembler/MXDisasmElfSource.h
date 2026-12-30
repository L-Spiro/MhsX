#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmElfSource
	 * \brief An ELF file: Nintendo 3DS, DS, and Game Boy Advance ARM programs, PlayStation 2 Emotion Engine executables, I/O processor
	 *	modules (IRX), and x86 and x86-64 programs.
	 *
	 * Description: The loadable segments make one space.  Symbols come from the symbol tables; IRX modules also get names for their
	 *	import stubs and exports (module_number), and the Imports and Exports panes list them.  Sections whose names mark VU microcode
	 *	(.vutext and the like) become spaces of their own, decoded as Vector Unit code at VU addresses.  ARM symbols with bit 0 set and
	 *	the $t mapping symbols mark Thumb code, and the build attributes pick the processor (ARMv4T, ARMv5TE, or ARMv6K).
	 */
	class CDisasmElfSource : public CDisasmSource {
	public :
		CDisasmElfSource();
		virtual ~CDisasmElfSource();


		// == Enumerations.
		/** Results of Load(). */
		enum MX_LOAD_RESULTS : uint32_t {
			MX_LR_OK,																				/**< Loaded. */
			MX_LR_TOO_SMALL,																		/**< The file is too small to be an ELF file. */
			MX_LR_NOT_ELF,																			/**< The file does not start with the ELF signature. */
			MX_LR_BAD_HEADERS,																		/**< The headers are damaged. */
			MX_LR_UNSUPPORTED_MACHINE,																/**< The file is for a processor that cannot be disassembled. */
			MX_LR_NOTHING_LOADED,																	/**< The file has nothing to load. */
			MX_LR_OUT_OF_MEMORY,																	/**< Memory ran out. */
		};

		/** Limits. */
		enum MX_ELF_LIMITS : uint32_t {
			MX_EL_MAX_SPAN												= 64 * 1024 * 1024,		/**< The most addresses the main space covers. */
			MX_EL_MAX_SECTIONS											= 4096,					/**< The most sections read. */
			MX_EL_MAX_SEGMENTS											= 1024,					/**< The most program headers read. */
			MX_EL_MAX_SYMBOLS											= 1000000,				/**< The most symbols read. */
			MX_EL_MAX_RELOCATIONS										= 4000000,				/**< The most relocations read. */
		};


		// == Types.
		/** A run of addresses and the bytes of the file that fill it. */
		struct MX_RUN {
			uint64_t													ui64Address = 0;		/**< The first address. */
			uint64_t													ui64Size = 0;			/**< The number of addresses. */
			uint64_t													ui64FileOffset = 0;		/**< The offset of the first byte in the file. */
			uint64_t													ui64FileSize = 0;		/**< The number of bytes that come from the file (the rest are 0). */
		};

		/** A section. */
		struct MX_SECTION {
			CSecureWString												swsName;				/**< The name. */
			uint64_t													ui64Address = 0;		/**< The address (after placing, for relocatable files). */
			uint64_t													ui64Size = 0;			/**< The size. */
			uint64_t													ui64FileOffset = 0;		/**< The offset in the file. */
			uint64_t													ui64Flags = 0;			/**< SHF_* flags. */
			uint32_t													ui32Type = 0;			/**< SHT_* type. */
			uint32_t													ui32Link = 0;			/**< sh_link. */
			uint32_t													ui32Info = 0;			/**< sh_info. */
			uint64_t													ui64EntrySize = 0;		/**< sh_entsize. */
		};

		/** A space of VU microcode. */
		struct MX_VU_SPACE {
			CSecureWString												swsName;				/**< The name (the section's). */
			uint64_t													ui64FileOffset = 0;		/**< The offset of the code in the file. */
			uint64_t													ui64Size = 0;			/**< The size of the code. */
		};


		// == Functions.
		/**
		 * Loads an ELF file.
		 *
		 * \param _vFile The file (taken).
		 * \param _swsName The file name.
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName );

		/**
		 * Determines whether bytes start an ELF file.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if the bytes start with the ELF signature.
		 **/
		static bool													IsElf( const uint8_t * _pui8Bytes, size_t _sSize );

		/**
		 * Gets the number of spaces.
		 *
		 * \return Returns the number of spaces.
		 **/
		virtual size_t												Spaces() const override { return m_vFile.empty() ? 0 : 1 + m_vVuSpaces.size(); }

		/**
		 * Describes a space.
		 *
		 * \param _sSpace The space.
		 * \param _sSpaceInfo Receives the description.
		 * \return Returns true if the space exists.
		 **/
		virtual bool												Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes wanted.
		 * \return Returns the number of bytes read (reading stops at the first address that has none).
		 **/
		virtual size_t												Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Gets the name of the file.
		 *
		 * \return Returns the name.
		 **/
		virtual CSecureWString										Name() const override { return m_swsName; }

		/**
		 * Gets the offset in the file of an address.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the byte comes from the file.
		 **/
		virtual bool												FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const override;

		/**
		 * Gets how the bytes of a space can be changed.
		 *
		 * \param _sSpace The space.
		 * \return Returns MX_PT_FILE.
		 **/
		virtual uint8_t												PatchTarget( size_t _sSpace ) const override { return (_sSpace < Spaces()) ? uint8_t( MX_PT_FILE ) : uint8_t( MX_PT_NONE ); }

		/**
		 * Changes bytes of the file.
		 *
		 * \param _ui64Offset The offset.
		 * \param _pui8Src The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes changed.
		 **/
		virtual size_t												PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) override;

		/**
		 * Gets the file as it is now.
		 *
		 * \return Returns the file.
		 **/
		virtual const std::vector<uint8_t> *						FileImage() const override { return m_vFile.empty() ? nullptr : &m_vFile; }

		/**
		 * Gets the address of a byte of the file.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Offset The offset in the file.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the byte is loaded in the space.
		 **/
		virtual bool												AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const override;

		/**
		 * Determines whether bytes are changed by relocations.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if a relocation touches the bytes.
		 **/
		virtual bool												Relocated( size_t _sSpace, uint64_t _ui64Address, size_t _sSize ) const override;

		/**
		 * Gets the symbols of a space.
		 *
		 * \param _sSpace The space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void												Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const override;

		/**
		 * Gets the segments (sections) of a space.
		 *
		 * \param _sSpace The space.
		 * \param _vSegments Receives the segments.
		 **/
		virtual void												Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const override;

		/**
		 * Gets the imports (IRX import stubs).
		 *
		 * \param _sSpace The space.
		 * \param _vImports Receives the imports.
		 **/
		virtual void												Imports( size_t _sSpace, std::vector<MX_IMPORT_INFO> &_vImports ) const override;

		/**
		 * Gets the exports (IRX export tables and exported symbols).
		 *
		 * \param _sSpace The space.
		 * \param _vExports Receives the exports.
		 **/
		virtual void												Exports( size_t _sSpace, std::vector<MX_EXPORT_INFO> &_vExports ) const override;

		/**
		 * Gets the instruction set of the main space.
		 *
		 * \return Returns an MX_DIS_ARCHITECTURE value.
		 **/
		uint32_t													Architecture() const { return m_ui32Architecture; }

		/**
		 * Gets the type of the file (e_type).
		 *
		 * \return Returns the type: 1 relocatable, 2 executable, 3 shared object, 0xFF80 PlayStation 2 IOP module.
		 **/
		uint32_t													FileType() const { return m_ui32FileType; }

		/**
		 * Determines whether the file is a 64-bit ELF file.
		 *
		 * \return Returns true for ELFCLASS64.
		 **/
		bool														Is64() const { return m_b64; }

		/**
		 * Gets the sections.
		 *
		 * \return Returns the sections.
		 **/
		const std::vector<MX_SECTION> &								Sections() const { return m_vSections; }

		/**
		 * Gets the number of VU microcode spaces.
		 *
		 * \return Returns the number of spaces after the first.
		 **/
		size_t														VuSpaces() const { return m_vVuSpaces.size(); }


	protected :
		// == Members.
		/** The file. */
		std::vector<uint8_t>										m_vFile;
		/** The file name. */
		CSecureWString												m_swsName;
		/** The loaded runs, sorted by address. */
		std::vector<MX_RUN>											m_vRuns;
		/** The sections. */
		std::vector<MX_SECTION>										m_vSections;
		/** The VU microcode spaces. */
		std::vector<MX_VU_SPACE>									m_vVuSpaces;
		/** The symbols. */
		std::vector<MX_SYMBOL>										m_vSymbols;
		/** The imports. */
		std::vector<MX_IMPORT_INFO>									m_vImports;
		/** The exports. */
		std::vector<MX_EXPORT_INFO>									m_vExports;
		/** Relocated spans ((address << 8) | size), sorted. */
		std::vector<uint64_t>										m_vRelocations;
		/** The first address of the main space. */
		uint64_t													m_ui64First = 0;
		/** The number of addresses of the main space. */
		uint64_t													m_ui64Size = 0;
		/** The instruction set. */
		uint32_t													m_ui32Architecture = MX_DA_UNKNOWN;
		/** The type of the file (e_type). */
		uint32_t													m_ui32FileType = 0;
		/** The CPU model (CDisasmArm::MX_MODELS for ARM files). */
		uint32_t													m_ui32Model = 0;
		/** True for a 64-bit file. */
		bool														m_b64 = false;


		// == Functions.
		/**
		 * Reads a little-endian value from the file.
		 *
		 * \param _ui64Offset The offset.
		 * \param _ui32Bytes The size, in bytes (1 to 8).
		 * \return Returns the value, or 0 if it is outside the file.
		 **/
		uint64_t													FileValue( uint64_t _ui64Offset, uint32_t _ui32Bytes ) const;

		/**
		 * Reads a zero-terminated name from the file.
		 *
		 * \param _ui64Offset The offset.
		 * \param _sMax The most characters.
		 * \return Returns the name (non-printable characters become middle dots).
		 **/
		CSecureWString												FileString( uint64_t _ui64Offset, size_t _sMax ) const;

		/**
		 * Reads the processor an ARM file was built for from its build attributes (.ARM.attributes, Tag_CPU_arch).
		 *
		 * \param _ui64Offset The offset of the section.
		 * \param _ui64Size The size of the section.
		 * \return Returns a CDisasmArm::MX_MODELS value (0, ARMv6K, if the attributes say nothing older).
		 **/
		uint32_t													ArmModel( uint64_t _ui64Offset, uint64_t _ui64Size ) const;

		/**
		 * Finds the import and export tables of an IRX module.
		 **/
		void														FindIrxTables();

		/**
		 * Reads a 32-bit word at an address of the main space.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Value Receives the word.
		 * \return Returns true if the word could be read.
		 **/
		bool														ReadWord( uint64_t _ui64Address, uint32_t &_ui32Value ) const;
	};

}	// namespace mx
