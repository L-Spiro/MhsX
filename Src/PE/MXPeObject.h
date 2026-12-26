#pragma once

#include "../Files/MXFile.h"
#include "MXPeStructs.h"

#include <LSWWin.h>

#include <string>
#include <vector>

namespace mx {

	class CPeObject {
	public :
		CPeObject();
		~CPeObject();

		// == Enumerations.
		enum : uint32_t {
			MX_ERROR						= 0xFFFFFFFF,
		};

		/** How serious a validation finding is. */
		enum MX_FINDING_SEVERITY : uint32_t {
			MX_FS_INFO,													/**< Information only. */
			MX_FS_WARNING,												/**< Unusual but loadable. */
			MX_FS_ERROR,												/**< Malformed or inconsistent. */
		};

		/** Validation findings.  ui32Index, ui64Value0, and ui64Value1 of MX_VALIDATION_FINDING are described with each. */
		enum MX_FINDING : uint32_t {
			MX_F_CHECKSUM_MISMATCH,										/**< The stored checksum (ui64Value0) does not match the computed checksum (ui64Value1). */
			MX_F_CHECKSUM_ZERO,											/**< No checksum is stored. */
			MX_F_ENTRY_OUTSIDE_SECTIONS,								/**< The entry point (ui64Value0) is not inside any section. */
			MX_F_ENTRY_NOT_EXECUTABLE,									/**< The entry point (ui64Value0) is inside section ui32Index, which is not executable. */
			MX_F_SECTION_BEYOND_EOF,									/**< The raw data of section ui32Index ends at ui64Value0, past the end of the file (ui64Value1). */
			MX_F_SECTION_RAW_OVERLAP,									/**< The raw data of section ui32Index overlaps that of section ui64Value0. */
			MX_F_SECTION_VA_OVERLAP,									/**< The memory of section ui32Index overlaps that of section ui64Value0. */
			MX_F_SECTION_RAW_MISALIGNED,								/**< The raw data of section ui32Index (ui64Value0) is not aligned to FileAlignment (ui64Value1). */
			MX_F_SECTION_VA_MISALIGNED,									/**< The address of section ui32Index (ui64Value0) is not aligned to SectionAlignment (ui64Value1). */
			MX_F_SECTION_WRITE_EXECUTE,									/**< Section ui32Index is both writable and executable. */
			MX_F_SIZE_OF_IMAGE,											/**< SizeOfImage (ui64Value0) does not match the aligned end of the last section (ui64Value1). */
			MX_F_SIZE_OF_HEADERS,										/**< SizeOfHeaders (ui64Value0) is smaller than the headers (ui64Value1) or not aligned to FileAlignment. */
			MX_F_FILE_ALIGNMENT,										/**< FileAlignment (ui64Value0) is not a power of 2 between 512 and 65,536. */
			MX_F_SECTION_ALIGNMENT,										/**< SectionAlignment (ui64Value0) is smaller than FileAlignment (ui64Value1) or not a power of 2. */
			MX_F_DIRECTORY_OUTSIDE,										/**< Data directory ui32Index (ui64Value0, size ui64Value1) lies outside of the image. */
			MX_F_CERTIFICATE_OUTSIDE,									/**< The certificate table (file offset ui64Value0, size ui64Value1) lies outside of the file. */
			MX_F_OVERLAY,												/**< ui64Value1 bytes of data follow the last section at file offset ui64Value0. */
			MX_F_NO_SECTIONS,											/**< The file has no sections. */
		};


		// == Types.
		/** A validation finding. */
		struct MX_VALIDATION_FINDING {
			MX_FINDING						fFinding;					/**< The finding. */
			MX_FINDING_SEVERITY				fsSeverity;					/**< How serious it is. */
			uint32_t						ui32Index;					/**< A section or directory index, depending on fFinding. */
			uint64_t						ui64Value0;					/**< A value, depending on fFinding. */
			uint64_t						ui64Value1;					/**< A value, depending on fFinding. */
		};

		/** An entry in the Rich header (one tool used to build the file). */
		struct MX_RICH_ENTRY {
			uint16_t						ui16ProductId;				/**< The product (tool) ID. */
			uint16_t						ui16Build;					/**< The build number of the tool. */
			uint32_t						ui32Count;					/**< The number of objects built with the tool. */
		};

		/** A debug-directory entry. */
		struct MX_DEBUG_INFO {
			MX_IMAGE_DEBUG_DIRECTORY		iddDir;						/**< The directory entry. */
			bool							bCodeView;					/**< True if CodeView (PDB) information was decoded. */
			bool							bRsds;						/**< True for an RSDS (PDB 7.0) record, false for NB10 (PDB 2.0). */
			uint8_t							ui8Guid[16];				/**< The PDB GUID (RSDS) or the first 4 bytes are the signature (NB10). */
			uint32_t						ui32Age;					/**< The PDB age. */
			std::string						sPdbPath;					/**< The PDB path (UTF-8). */
			uint32_t						ui32ExDllCharacteristics;	/**< For IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS, the extended DLL characteristics. */
		};

		/** A string from the version resource. */
		struct MX_VERSION_STRING {
			std::wstring					wsKey;						/**< The name of the string. */
			std::wstring					wsValue;					/**< The value. */
		};

		/** The version resource. */
		struct MX_VERSION_INFO {
			bool							bHasFixed = false;			/**< True if the fixed file information was found. */
			uint32_t						ui32FileVersionMs = 0;		/**< The high 32 bits of the file version. */
			uint32_t						ui32FileVersionLs = 0;		/**< The low 32 bits of the file version. */
			uint32_t						ui32ProductVersionMs = 0;	/**< The high 32 bits of the product version. */
			uint32_t						ui32ProductVersionLs = 0;	/**< The low 32 bits of the product version. */
			uint32_t						ui32FileFlags = 0;			/**< The file flags (already masked). */
			uint32_t						ui32FileOs = 0;				/**< The operating system. */
			uint32_t						ui32FileType = 0;			/**< The file type. */
			std::vector<MX_VERSION_STRING>	vStrings;					/**< The strings, in the order found. */
		};

		/** An entry in the certificate (Authenticode) table. */
		struct MX_CERTIFICATE {
			uint64_t						ui64FileOffset;				/**< The file offset of the WIN_CERTIFICATE structure. */
			uint32_t						ui32Length;					/**< dwLength. */
			uint16_t						ui16Revision;				/**< wRevision. */
			uint16_t						ui16Type;					/**< wCertificateType. */
		};

		/** An import descriptor (from the import directory or the delay-load import directory). */
		struct MX_IMPORT_MODULE {
			bool							bDelay = false;				/**< True for a delay-load descriptor (IMAGE_DELAYLOAD_DESCRIPTOR). */
			uint32_t						ui32Index = 0;				/**< The index of the descriptor within its directory. */
			uint64_t						ui64DescRva = 0;			/**< The RVA of the descriptor. */
			std::string						sName;						/**< The name of the DLL. */
			uint32_t						ui32NameRva = 0;			/**< The RVA of the DLL name. */
			uint32_t						ui32LookupRva = 0;			/**< The RVA of the lookup table used (OriginalFirstThunk, or FirstThunk if it is 0; the import name table for delay loads). */
			uint32_t						ui32AddressRva = 0;			/**< The RVA of the import address table (FirstThunk). */
			uint32_t						ui32OriginalFirstThunk = 0;	/**< OriginalFirstThunk as stored. */
			uint32_t						ui32FirstThunk = 0;			/**< FirstThunk as stored. */
			uint32_t						ui32TimeDateStamp = 0;		/**< TimeDateStamp. */
			uint32_t						ui32ForwarderChain = 0;		/**< ForwarderChain (normal imports only). */
			uint32_t						ui32Attributes = 0;			/**< Attributes (delay loads only; bit 0 set means the fields are RVAs). */
			uint32_t						ui32DelayFields[8] = {};	/**< The raw fields of a delay-load descriptor. */
			uint32_t						ui32ModuleHandleRva = 0;	/**< The RVA of the module-handle storage (delay loads only). */
			uint32_t						ui32BoundIatRva = 0;		/**< The RVA of the bound IAT (delay loads only). */
			uint32_t						ui32UnloadIatRva = 0;		/**< The RVA of the unload IAT (delay loads only). */
			uint32_t						ui32FunctionCount = 0;		/**< The number of functions (thunks before the terminator). */
			size_t							sFirstFunction = 0;			/**< The index of the first function in ImportFunctions(). */
			bool							bLookupTerminated = false;	/**< True if the lookup table ends with a zero thunk. */
			bool							bAddressTerminated = false;	/**< True if the address table ends with a zero thunk. */
			uint64_t						ui64AddressTerminator = 0;	/**< The value of the thunk after the last address-table entry. */
			bool							bTruncated = false;			/**< True if the tables could not be read to their ends. */
		};

		/** An imported function. */
		struct MX_IMPORT_FUNCTION {
			size_t							sModule = 0;				/**< The index of the descriptor in ImportModules(). */
			uint32_t						ui32Index = 0;				/**< The index of the function within its descriptor's tables. */
			bool							bByOrdinal = false;			/**< True if the function is imported by ordinal. */
			bool							bBoundOnly = false;			/**< True if there is no lookup table and the address table holds bound addresses (no name can be read). */
			uint16_t						ui16Ordinal = 0;			/**< The ordinal (ordinal imports). */
			uint16_t						ui16Hint = 0;				/**< The hint (named imports). */
			std::string						sName;						/**< The name (named imports). */
			uint64_t						ui64LookupRva = 0;			/**< The RVA of the lookup-table entry. */
			uint64_t						ui64AddressRva = 0;			/**< The RVA of the address-table entry. */
			uint64_t						ui64LookupValue = 0;		/**< The value of the lookup-table entry. */
			uint64_t						ui64AddressValue = 0;		/**< The value of the address-table entry. */
			bool							bAddressRead = false;		/**< True if the address-table entry was read. */
			uint64_t						ui64HintNameRva = 0;		/**< The RVA of the IMAGE_IMPORT_BY_NAME structure (named imports). */
			std::vector<uint8_t>			vHintName;					/**< The bytes of the IMAGE_IMPORT_BY_NAME structure, including the terminator. */
		};

		/** An entry of the bound import directory. */
		struct MX_BOUND_IMPORT {
			std::string						sName;						/**< The name of the DLL. */
			uint32_t						ui32TimeDateStamp = 0;		/**< The time stamp of the DLL it was bound to. */
			uint16_t						ui16Forwarders = 0;			/**< The number of forwarder references that follow the entry. */
			bool							bForwarder = false;			/**< True if this entry is a forwarder reference of the previous module. */
		};

		/** An entry of the Export Name Pointer Table and its matching Export Ordinal Table entry. */
		struct MX_EXPORT_NAME {
			uint32_t						ui32NameIndex = 0;			/**< The index shared by the name pointer table and the ordinal table. */
			uint32_t						ui32NameRva = 0;			/**< The name pointer (the RVA of the name string). */
			uint16_t						ui16EatIndex = 0;			/**< The ordinal-table value (an index into the Export Address Table). */
			std::string						sName;						/**< The name. */
			bool							bNameRead = false;			/**< True if the name string was read. */
		};

		/** An entry of the Export Address Table. */
		struct MX_EXPORT_ENTRY {
			uint32_t						ui32Index = 0;				/**< The zero-based index into the Export Address Table. */
			uint32_t						ui32Rva = 0;				/**< The RVA stored in the entry (0 for an unused slot). */
			bool							bRead = false;				/**< True if the entry was read. */
			bool							bForwarder = false;			/**< True if the RVA lies within the export directory (a forwarder string). */
			std::string						sForwarder;					/**< The forwarder string. */
			std::vector<uint32_t>			vNames;						/**< The indices (in ExportNames()) of the names that refer to this entry. */
		};


		// == Types.
		// A section of data in the file, including to/from relocation offsets.
		struct MX_SECTION_DATA {
			uint64_t						ui64FileOffset;				// Address in the file where this data lives.
			uint64_t						ui64RelocAddress;			// Address (from 0x00000000) where this data has been moved.  This address + ImageBase() = address if loaded to RAM.
			std::vector<uint8_t>			vData;						// The raw data in this section.
		};

		// An export.
		struct MX_EXPORT {
			uint16_t						uiOrdinal;					// Ordinal.
			std::string						sName;						// Name of the function.
			uint64_t						uiAddress;					// Address of the export.
			uint64_t						ui64FileOffsetOrd;			// File address of the ordinal.
			uint64_t						ui64FileOffsetName;			// File address of the name.
			uint64_t						ui64FileOffsetAddr;			// File address of the address.
			uint64_t						ui64FileOffsetEat;			// File address of the Export Address Table entry the export uses.

		};

		// An import.
		struct MX_IMPORT {
			uint16_t						uiOrdinal;					// Ordinal.
			std::string						sName;						// Name of the function.
			uint64_t						ui64FileOffset;				// File offset where this import was found.
			BOOL							bBound;						// Bound to a static address?
		};

		// A base relocation.
		struct MX_BASE_RELOC {
			MX_IMAGE_BASE_RELOCATION *		pibrReloc;					// Pointer to the start of the set of relocations.
			uint32_t						uiTotal;					// Total relocations.
			uint16_t *						puiOffsets;					// Pointer to an array of relocations.
			uint64_t						ui64FileOffset;				// File offset where this relocation was found.
		};

		// An extracted resource with context.
		struct MX_EXTRACTED_RESOURCE {
			std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY>
											vDirEntries;				// The whole directory tree leading up to this resource.
			MX_IMAGE_RESOURCE_DATA_ENTRY	irdeDataEntry;				// The data for this resource.
			std::vector<uint8_t>			vResourceData;				// The actual resource bytes.
		};


		// == Functions.
		BOOL								LoadImageFromFile( const wchar_t * _pwcPath );
		BOOL								LoadImageFromMemory( CFile &_fFile );

		BOOL								Is64() const { return m_woWinOpt.Magic == MX_IMAGE_NT_OPTIONAL_HDR64_MAGIC; }
		uint32_t							NumberOfRvaAndSizes() const { return static_cast<uint32_t>(m_vDataDirectories.size()); }
		uint64_t							ImageBase() const { return m_uiImageBase; }
		uint64_t							FileOffsetToRelocAddress( uint64_t _uiFileAddr ) const;	// File offset to a file offset that accounts for relocations of sections.  Add ImageBase() to this to get the RAM address.
		uint64_t							RelocAddressToFileOffset( uint64_t _uiRelocAddr ) const;
		uint64_t							NameOfSectionByRelocAddress( uint64_t _uiRelocAddr, std::string &_sReturn ) const; // Returns the offset into the section.
		BOOL								HasImportDesc() const { return m_vDataDirectories.size() > MX_IMAGE_DIRECTORY_ENTRY_IMPORT && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].Size; }
		BOOL								HasExportDesc() const { return m_vDataDirectories.size() > MX_IMAGE_DIRECTORY_ENTRY_EXPORT && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].Size; }
		BOOL								HasResourceDesc() const { return m_vDataDirectories.size() > MX_IMAGE_DIRECTORY_ENTRY_RESOURCE && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].Size; }
		BOOL								HasRelocDesc() const { return m_vDataDirectories.size() > MX_IMAGE_DIRECTORY_ENTRY_BASERELOC && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress && m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].Size; }
		VOID								ImportDllNameByIndex( uint32_t _ui32Index, std::string &_sReturn ) const;
		VOID								GetExportDllName( std::string &_sReturn ) const;
		VOID								GetString( uint64_t _uiRelocAddr, std::string &_sReturn ) const;
		VOID								GetSizedWideString( uint64_t _uiRelocAddr, std::string &_sReturn ) const;
		const MX_DOS_HEADER &				DosHeader() const { return m_dhDosHeader; }
		const std::vector<uint8_t> &		DosStub() const { return m_vDosStub; }
		const MX_COFF_HEADER &				CoffHeader() const { return m_chHeader; }
		const MX_COFF_WINDOW_OPT &			WinHeader() const { return m_woWinOpt; }
		const MX_COFF_WINDOWS_PE32 &		Win32Header() const { return m_cwpWin32; }
		const MX_COFF_WINDOWS_PE64 &		Win64Header() const { return m_cwpWin64; }
		const std::vector<MX_DATA_DIRECTORY> &
											DataDirectory() const { return m_vDataDirectories; }
		const std::vector<MX_IMAGE_SECTION_HEADER> &
											Sections() const { return m_vSections; }
		const std::vector<MX_SECTION_DATA> &SectionData() const { return m_vSectionData; }
		const MX_IMAGE_EXPORT_DIRECTORY *	ExportDescriptor() const { return m_piedExportDesc; }
		const std::vector<MX_IMAGE_IMPORT_DESCRIPTOR *> &
											ImportDescriptor() const { return m_vImportDesc; }
		const MX_IMAGE_RESOURCE_DIRECTORY *	ResourceDescriptor() const { return m_pirdResourceDir; }
		const std::vector<CPeObject::MX_BASE_RELOC> &
											BaseRelocs() const { return m_vBaseRelocations; }
		uint64_t							ReadRelocBytes( uint64_t _uiAddr, VOID * _pvDst, uint64_t _uiTotal ) const; // Expects _uiAddr to be translated from a file offset via FileOffsetToRelocAddress();
		uint32_t							RelocAddrToRelocIndexAndOffset( uint64_t _uiAddr, uint32_t &_uiOffset ) const; // Expects _uiAddr to be translated from a file offset via FileOffsetToRelocAddress();

		VOID								GetExports( std::vector<CPeObject::MX_EXPORT> &_vReturn ) const;
		VOID								GetImportsFromImportDescByIndex( uint32_t _ui32Index, std::vector<CPeObject::MX_IMPORT> &_vReturn ) const;
		
		// Returns the address without modification or 0.
		uint64_t							GetExportAddress( const char * _pcExport ) const;

		uint32_t							DosHeaderOffset() const { return m_uiDosHeaderOffset; }
		uint32_t							DosStubOffset() const { return m_uiDosStubOffset; }
		uint32_t							CoffHeaderOffset() const { return m_uiCoffHeaderOffset; }
		uint32_t							WinHeaderOffset() const { return m_uiWinOptHeaderOffset; }
		uint32_t							WinXHeaderOffset() const { return m_uiWin6432HeaderOffset; }
		uint32_t							DataDirsOffset() const { return m_uiDataDirsOffset; }
		uint32_t							SectionsOffset() const { return m_uiSectionsOffset; }
		uint32_t							ExportDescriptorOffset() const { return m_uiExportOffset; }
		uint32_t							ImportDescriptorOffset() const { return m_uiImportOffset; }
		uint32_t							ResourceDescriptorOffset() const { return m_uiResourceOffset; }

		VOID								RelocAddressToStringwithSection( uint64_t _uiRelocAddr, std::string &_sReturn ) const;

		// _uiAddr is given as a RAM address, and this determines if the given address falls within the memory this file would use if properly loaded to memory and expanded starting from its image base.
		BOOL								AddressIsInLoadedFile( uint64_t _uiAddr ) const;
		// _uiAddr is a file offset.
		BOOL								RelocAddressIsInFile( uint64_t _uiAddr ) const;

		const std::wstring &				GetPath() const { return m_wsPath; }
		VOID								SetPath( const wchar_t * _pwcPath ) { m_wsPath = _pwcPath ? _pwcPath : L""; }	// _pwcPath can be NULL.

		// Fills a vector with a resource.
		bool								GetResource( const MX_IMAGE_RESOURCE_DATA_ENTRY * _irdeResource, std::vector<uint8_t> &_vResult ) const;

		// Gathers all resources.
		bool								GetAllResources( std::vector<MX_EXTRACTED_RESOURCE> &_vResult ) const;

		/**
		 * Gets the size of the file.
		 *
		 * \return Returns the size of the file in bytes.
		 **/
		uint64_t							FileSize() const { return m_ui64FileSize; }

		/**
		 * Reads bytes at a file offset by opening the file.
		 *
		 * \param _ui64Offset The file offset.
		 * \param _pvDst Receives the bytes.
		 * \param _ui32Size The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool								ReadFileBytes( uint64_t _ui64Offset, void * _pvDst, uint32_t _ui32Size ) const;

		/**
		 * Gets the file offset of the overlay (data after the last section), or 0 if there is none.
		 *
		 * \return Returns the file offset of the overlay.
		 **/
		uint64_t							OverlayOffset() const { return m_ui64OverlayOffset; }

		/**
		 * Gets the size of the overlay (data after the last section).
		 *
		 * \return Returns the size of the overlay in bytes.
		 **/
		uint64_t							OverlaySize() const { return m_ui64OverlaySize; }

		/**
		 * Gets the file offset of the end of the headers and section data (the start of the overlay, if any).
		 *
		 * \return Returns the end of the mapped part of the file.
		 **/
		uint64_t							EndOfImageData() const { return m_ui64EndOfImageData; }

		/**
		 * Determines whether the whole file was read to compute its checksum, hashes, and entropy.  Files larger than 1 GB are not
		 *	read (to keep loading fast), so these are not computed for them.
		 *
		 * \return Returns true if FileChecksum(), Md5(), Sha1(), Sha256(), Crc32(), and FileEntropy() are valid.
		 **/
		bool								FileStatsComputed() const { return m_bFileStats; }

		/**
		 * Sets whether loading computes the file statistics (hashes, checksum, and entropy).  Call before loading.
		 *
		 * \param _bCompute If false, the statistics are skipped, which makes loading much faster for large files.
		 **/
		void								SetComputeFileStats( bool _bCompute ) { m_bComputeFileStats = _bCompute; }

		/**
		 * Gets the PE checksum computed from the file.
		 *
		 * \return Returns the computed checksum.
		 **/
		uint32_t							FileChecksum() const { return m_ui32ComputedChecksum; }

		/**
		 * Gets the MD5 hash of the file.
		 *
		 * \return Returns a pointer to 16 bytes.
		 **/
		const uint8_t *						Md5() const { return m_ui8Md5; }

		/**
		 * Gets the SHA-1 hash of the file.
		 *
		 * \return Returns a pointer to 20 bytes.
		 **/
		const uint8_t *						Sha1() const { return m_ui8Sha1; }

		/**
		 * Gets the SHA-256 hash of the file.
		 *
		 * \return Returns a pointer to 32 bytes.
		 **/
		const uint8_t *						Sha256() const { return m_ui8Sha256; }

		/**
		 * Gets the CRC-32 of the file.
		 *
		 * \return Returns the CRC-32 of the file.
		 **/
		uint32_t							Crc32() const { return m_ui32Crc32; }

		/**
		 * Gets the Shannon entropy of the whole file.
		 *
		 * \return Returns the entropy in bits per byte (0-8).
		 **/
		double								FileEntropy() const { return m_dFileEntropy; }

		/**
		 * Gets the Shannon entropy of the raw data of a section.
		 *
		 * \param _sIdx The index of the section.
		 * \return Returns the entropy in bits per byte (0-8), or 0 if the section has no raw data or the index is invalid.
		 **/
		double								SectionEntropy( size_t _sIdx ) const { return _sIdx < m_vSectionEntropy.size() ? m_vSectionEntropy[_sIdx] : 0.0; }

		/**
		 * Gets the name of a section.  Long names ("/4" and so on) are looked up in the COFF string table.
		 *
		 * \param _sIdx The index of the section.
		 * \return Returns the name of the section, or an empty string if the index is invalid.
		 **/
		std::string							SectionName( size_t _sIdx ) const;

		/**
		 * Gets the index of the section that contains a relative virtual address.
		 *
		 * \param _ui32Rva The relative virtual address.
		 * \return Returns the index of the section or MX_ERROR.
		 **/
		uint32_t							SectionByRva( uint32_t _ui32Rva ) const;

		/**
		 * Gets the Subsystem field of the optional header.
		 *
		 * \return Returns the subsystem.
		 **/
		uint16_t							Subsystem() const { return Is64() ? m_cwpWin64.Subsystem : m_cwpWin32.Subsystem; }

		/**
		 * Gets the DllCharacteristics field of the optional header.
		 *
		 * \return Returns the DLL characteristics.
		 **/
		uint16_t							DllCharacteristics() const { return Is64() ? m_cwpWin64.DllCharacteristics : m_cwpWin32.DllCharacteristics; }

		/**
		 * Gets the SizeOfImage field of the optional header.
		 *
		 * \return Returns the size of the image.
		 **/
		uint32_t							SizeOfImage() const { return Is64() ? m_cwpWin64.SizeOfImage : m_cwpWin32.SizeOfImage; }

		/**
		 * Gets the SizeOfHeaders field of the optional header.
		 *
		 * \return Returns the size of the headers.
		 **/
		uint32_t							SizeOfHeaders() const { return Is64() ? m_cwpWin64.SizeOfHeaders : m_cwpWin32.SizeOfHeaders; }

		/**
		 * Gets the FileAlignment field of the optional header.
		 *
		 * \return Returns the file alignment.
		 **/
		uint32_t							FileAlignment() const { return Is64() ? m_cwpWin64.FileAlignment : m_cwpWin32.FileAlignment; }

		/**
		 * Gets the SectionAlignment field of the optional header.
		 *
		 * \return Returns the section alignment.
		 **/
		uint32_t							SectionAlignment() const { return Is64() ? m_cwpWin64.SectionAlignment : m_cwpWin32.SectionAlignment; }

		/**
		 * Gets the CheckSum field of the optional header.
		 *
		 * \return Returns the stored checksum.
		 **/
		uint32_t							StoredChecksum() const { return Is64() ? m_cwpWin64.CheckSum : m_cwpWin32.CheckSum; }

		/**
		 * Gets the operating-system version fields of the optional header.
		 *
		 * \param _ui16Major Receives the major version.
		 * \param _ui16Minor Receives the minor version.
		 **/
		void								OsVersion( uint16_t &_ui16Major, uint16_t &_ui16Minor ) const {
			_ui16Major = Is64() ? m_cwpWin64.MajorOperatingSystemVersion : m_cwpWin32.MajorOperatingSystemVersion;
			_ui16Minor = Is64() ? m_cwpWin64.MinorOperatingSystemVersion : m_cwpWin32.MinorOperatingSystemVersion;
		}

		/**
		 * Gets the subsystem version fields of the optional header.
		 *
		 * \param _ui16Major Receives the major version.
		 * \param _ui16Minor Receives the minor version.
		 **/
		void								SubsystemVersion( uint16_t &_ui16Major, uint16_t &_ui16Minor ) const {
			_ui16Major = Is64() ? m_cwpWin64.MajorSubsystemVersion : m_cwpWin32.MajorSubsystemVersion;
			_ui16Minor = Is64() ? m_cwpWin64.MinorSubsystemVersion : m_cwpWin32.MinorSubsystemVersion;
		}

		/**
		 * Determines whether a data directory is present (has an address and a size).
		 *
		 * \param _ui32Dir The directory index (MX_IMAGE_DIRECTORY_ENTRY_*).
		 * \return Returns true if the directory exists and is not empty.
		 **/
		bool								HasDirectory( uint32_t _ui32Dir ) const { return _ui32Dir < m_vDataDirectories.size() && m_vDataDirectories[_ui32Dir].VirtualAddress && m_vDataDirectories[_ui32Dir].Size; }

		/**
		 * Gets the entries of the Rich header (the build tools recorded by Microsoft linkers).
		 *
		 * \return Returns the entries; empty if there is no Rich header.
		 **/
		const std::vector<MX_RICH_ENTRY> &	RichEntries() const { return m_vRichEntries; }

		/**
		 * Determines whether the file has a Rich header.
		 *
		 * \return Returns true if a Rich header was found.
		 **/
		bool								HasRichHeader() const { return m_bHasRich; }

		/**
		 * Gets the file offset of the Rich header ("DanS").
		 *
		 * \return Returns the file offset of the Rich header.
		 **/
		uint32_t							RichHeaderOffset() const { return m_ui32RichOffset; }

		/**
		 * Gets the XOR key (and stored checksum) of the Rich header.
		 *
		 * \return Returns the key.
		 **/
		uint32_t							RichHeaderKey() const { return m_ui32RichKey; }

		/**
		 * Gets the debug-directory entries.
		 *
		 * \return Returns the entries.
		 **/
		const std::vector<MX_DEBUG_INFO> &	DebugInfo() const { return m_vDebugInfo; }

		/**
		 * Gets the extended DLL characteristics (from IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS).
		 *
		 * \return Returns the extended DLL characteristics, or 0 if there are none.
		 **/
		uint32_t							ExDllCharacteristics() const;

		/**
		 * Gets the number of TLS callbacks.
		 *
		 * \return Returns the number of TLS callbacks.
		 **/
		uint32_t							TlsCallbackCount() const { return m_ui32TlsCallbacks; }

		/**
		 * Determines whether the load-configuration directory was decoded.
		 *
		 * \return Returns true if the load configuration is present.
		 **/
		bool								HasLoadConfig() const { return m_ui32LoadConfigSize != 0; }

		/**
		 * Gets the Size field of the load-configuration directory.
		 *
		 * \return Returns the size of the load-configuration structure.
		 **/
		uint32_t							LoadConfigSize() const { return m_ui32LoadConfigSize; }

		/**
		 * Gets the SecurityCookie field of the load-configuration directory.
		 *
		 * \return Returns the address of the security cookie, or 0.
		 **/
		uint64_t							SecurityCookie() const { return m_ui64SecurityCookie; }

		/**
		 * Gets the SEHandlerCount field of the load-configuration directory.
		 *
		 * \return Returns the number of safe exception handlers.
		 **/
		uint64_t							SafeSehCount() const { return m_ui64SafeSehCount; }

		/**
		 * Gets the GuardFlags field of the load-configuration directory.
		 *
		 * \return Returns the guard flags.
		 **/
		uint32_t							GuardFlags() const { return m_ui32GuardFlags; }

		/**
		 * Gets the GuardCFFunctionCount field of the load-configuration directory.
		 *
		 * \return Returns the number of Control Flow Guard targets.
		 **/
		uint64_t							GuardCfFunctionCount() const { return m_ui64GuardCfCount; }

		/**
		 * Determines whether the file is a .NET assembly (has a CLR header).
		 *
		 * \return Returns true if a CLR header was found.
		 **/
		bool								IsDotNet() const { return m_bClr; }

		/**
		 * Gets the CLR runtime version and flags.
		 *
		 * \param _ui16Major Receives the major runtime version.
		 * \param _ui16Minor Receives the minor runtime version.
		 * \return Returns the CLR flags.
		 **/
		uint32_t							ClrInfo( uint16_t &_ui16Major, uint16_t &_ui16Minor ) const {
			_ui16Major = m_ui16ClrMajor;
			_ui16Minor = m_ui16ClrMinor;
			return m_ui32ClrFlags;
		}

		/**
		 * Gets the entries of the certificate (Authenticode) table.
		 *
		 * \return Returns the entries.
		 **/
		const std::vector<MX_CERTIFICATE> &	Certificates() const { return m_vCertificates; }

		/**
		 * Gets every import descriptor (normal descriptors first, then delay-load descriptors).
		 *
		 * \return Returns the descriptors.
		 **/
		const std::vector<MX_IMPORT_MODULE> &	ImportModules() const { return m_vImportModules; }

		/**
		 * Gets every imported function, in descriptor order and table order.
		 *
		 * \return Returns the functions.
		 **/
		const std::vector<MX_IMPORT_FUNCTION> &	ImportFunctions() const { return m_vImportFunctions; }

		/**
		 * Gets the entries of the bound import directory.
		 *
		 * \return Returns the entries.
		 **/
		const std::vector<MX_BOUND_IMPORT> &	BoundImports() const { return m_vBoundImports; }

		/**
		 * Gets the entries of the Export Address Table.
		 *
		 * \return Returns the entries, in table order.
		 **/
		const std::vector<MX_EXPORT_ENTRY> &	ExportEntries() const { return m_vExportEntries; }

		/**
		 * Gets the entries of the Export Name Pointer Table (with their ordinal-table values).
		 *
		 * \return Returns the names, in table order.
		 **/
		const std::vector<MX_EXPORT_NAME> &	ExportNames() const { return m_vExportNames; }

		/**
		 * Gets the name of the exporting module from the export directory.
		 *
		 * \return Returns the name.
		 **/
		const std::string &					ExportModuleName() const { return m_sExportModuleName; }

		/**
		 * Finds an export by name.
		 *
		 * \param _sName The name.
		 * \return Returns the index of the entry in ExportEntries(), or SIZE_MAX.
		 **/
		size_t								FindExport( const std::string &_sName ) const;

		/**
		 * Finds an export by public ordinal.
		 *
		 * \param _ui32Ordinal The public ordinal.
		 * \return Returns the index of the entry in ExportEntries(), or SIZE_MAX if the ordinal is out of range or the slot is unused.
		 **/
		size_t								FindExportByOrdinal( uint32_t _ui32Ordinal ) const;

		/**
		 * Converts an RVA to a file offset.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _ui64Offset Receives the file offset.
		 * \return Returns true if the RVA is backed by data in the file.
		 **/
		bool								RvaToFileOffset( uint64_t _ui64Rva, uint64_t &_ui64Offset ) const;

		/**
		 * Gets the number of delay-loaded DLLs.
		 *
		 * \return Returns the number of delay-load descriptors.
		 **/
		uint32_t							DelayImportDllCount() const { return m_ui32DelayImports; }

		/**
		 * Gets the number of imported DLLs (not counting the terminating descriptor).
		 *
		 * \return Returns the number of imported DLLs.
		 **/
		uint32_t							ImportDllCount() const;

		/**
		 * Gets the total number of imported functions.
		 *
		 * \return Returns the number of imported functions.
		 **/
		uint64_t							ImportFunctionCount() const;

		/**
		 * Gets the number of exported functions.
		 *
		 * \return Returns the number of exported functions.
		 **/
		uint32_t							ExportCount() const { return (HasExportDesc() && ExportDescriptor()) ? ExportDescriptor()->NumberOfFunctions : 0; }

		/**
		 * Gets the number of named exports.
		 *
		 * \return Returns the number of exported names.
		 **/
		uint32_t							ExportNameCount() const { return (HasExportDesc() && ExportDescriptor()) ? ExportDescriptor()->NumberOfNames : 0; }

		/**
		 * Decodes the first version resource (RT_VERSION).
		 *
		 * \param _viInfo Receives the version information.
		 * \return Returns true if a version resource was found and decoded.
		 **/
		bool								GetVersionInfo( MX_VERSION_INFO &_viInfo ) const;

		/**
		 * Gets the validation findings made when the file was loaded.
		 *
		 * \return Returns the findings.
		 **/
		const std::vector<MX_VALIDATION_FINDING> &
											Findings() const { return m_vFindings; }

	protected :
		// == Members.
		MX_DOS_HEADER						m_dhDosHeader;
		std::vector<uint8_t>				m_vDosStub;
		MX_COFF_HEADER						m_chHeader;
		MX_COFF_WINDOW_OPT					m_woWinOpt;
		MX_COFF_WINDOWS_PE32				m_cwpWin32;
		MX_COFF_WINDOWS_PE64				m_cwpWin64;
		std::vector<MX_DATA_DIRECTORY>		m_vDataDirectories;
		std::vector<MX_IMAGE_SECTION_HEADER>m_vSections;
		std::vector<MX_SECTION_DATA>		m_vSectionData;
		MX_IMAGE_EXPORT_DIRECTORY *			m_piedExportDesc;
		std::vector<MX_IMAGE_IMPORT_DESCRIPTOR *>
											m_vImportDesc;
		MX_IMAGE_RESOURCE_DIRECTORY *		m_pirdResourceDir;
		std::vector<MX_BASE_RELOC>			m_vBaseRelocations;

		uint64_t							m_uiImageBase;

		uint32_t							m_uiDosHeaderOffset;
		uint32_t							m_uiDosStubOffset;
		uint32_t							m_uiCoffHeaderOffset;
		uint32_t							m_uiWinOptHeaderOffset;
		uint32_t							m_uiWin6432HeaderOffset;
		uint32_t							m_uiDataDirsOffset;
		uint32_t							m_uiSectionsOffset;
		uint32_t							m_uiExportOffset;
		uint32_t							m_uiImportOffset;
		uint32_t							m_uiResourceOffset;
		uint32_t							m_uiRelocOffset;

		std::wstring						m_wsPath;

		uint64_t							m_ui64FileSize = 0;							/**< The size of the file. */
		uint64_t							m_ui64OverlayOffset = 0;					/**< The file offset of the overlay. */
		uint64_t							m_ui64OverlaySize = 0;						/**< The size of the overlay. */
		uint64_t							m_ui64EndOfImageData = 0;					/**< The end of the headers and section data in the file. */
		bool								m_bFileStats = false;						/**< True if the file statistics were computed. */
		bool								m_bComputeFileStats = true;					/**< If false, loading skips the hashes and entropy (for quick scans such as dependency analysis). */
		uint32_t							m_ui32ComputedChecksum = 0;					/**< The computed PE checksum. */
		uint8_t								m_ui8Md5[16] = {};							/**< The MD5 hash of the file. */
		uint8_t								m_ui8Sha1[20] = {};							/**< The SHA-1 hash of the file. */
		uint8_t								m_ui8Sha256[32] = {};						/**< The SHA-256 hash of the file. */
		uint32_t							m_ui32Crc32 = 0;							/**< The CRC-32 of the file. */
		double								m_dFileEntropy = 0.0;						/**< The entropy of the file. */
		std::vector<double>					m_vSectionEntropy;							/**< The entropy of each section. */
		std::vector<MX_RICH_ENTRY>			m_vRichEntries;								/**< The Rich-header entries. */
		bool								m_bHasRich = false;							/**< True if there is a Rich header. */
		uint32_t							m_ui32RichOffset = 0;						/**< The file offset of the Rich header. */
		uint32_t							m_ui32RichKey = 0;							/**< The Rich-header key. */
		std::vector<MX_DEBUG_INFO>			m_vDebugInfo;								/**< The debug-directory entries. */
		uint32_t							m_ui32TlsCallbacks = 0;						/**< The number of TLS callbacks. */
		uint32_t							m_ui32LoadConfigSize = 0;					/**< The size of the load-configuration structure. */
		uint64_t							m_ui64SecurityCookie = 0;					/**< The address of the security cookie. */
		uint64_t							m_ui64SafeSehCount = 0;						/**< The number of safe exception handlers. */
		uint32_t							m_ui32GuardFlags = 0;						/**< The guard flags. */
		uint64_t							m_ui64GuardCfCount = 0;						/**< The number of Control Flow Guard targets. */
		bool								m_bClr = false;								/**< True if there is a CLR header. */
		uint16_t							m_ui16ClrMajor = 0;							/**< The major CLR runtime version. */
		uint16_t							m_ui16ClrMinor = 0;							/**< The minor CLR runtime version. */
		uint32_t							m_ui32ClrFlags = 0;							/**< The CLR flags. */
		std::vector<MX_CERTIFICATE>			m_vCertificates;							/**< The certificate-table entries. */
		uint32_t							m_ui32DelayImports = 0;						/**< The number of delay-load descriptors. */
		std::vector<MX_VALIDATION_FINDING>	m_vFindings;								/**< The validation findings. */
		std::vector<char>					m_vCoffStrings;								/**< The COFF string table (long section names such as "/4"). */
		std::vector<MX_IMPORT_MODULE>		m_vImportModules;							/**< The import descriptors (normal, then delay-load). */
		std::vector<MX_IMPORT_FUNCTION>		m_vImportFunctions;							/**< The imported functions. */
		std::vector<MX_BOUND_IMPORT>		m_vBoundImports;							/**< The bound import directory. */
		std::vector<MX_EXPORT_ENTRY>		m_vExportEntries;							/**< The Export Address Table. */
		std::vector<MX_EXPORT_NAME>			m_vExportNames;								/**< The Export Name Pointer Table and the Export Ordinal Table. */
		std::string							m_sExportModuleName;						/**< The name of the exporting module. */


		// == Functions.
		/**
		 * Loads the image from an opened file.  Called by LoadImageFromMemory(), which catches exceptions.
		 *
		 * \param _fFile The file, with its pointer at the start of the image.
		 * \return Returns TRUE if the file is a PE file that could be loaded.
		 **/
		BOOL								LoadImage( CFile &_fFile );

		/**
		 * Reads the whole file once to compute its checksum, hashes, CRC-32, and entropy.
		 *
		 * \param _fFile The file.
		 * \return Returns true if the whole file was read.
		 **/
		bool								ComputeFileStats( CFile &_fFile );

		/**
		 * Finds and decodes the Rich header in the DOS stub.
		 **/
		void								DecodeRichHeader();

		/**
		 * Reads the COFF string table, which holds long section names.
		 *
		 * \param _fFile The file.
		 **/
		void								ReadCoffStrings( CFile &_fFile );

		/**
		 * Decodes the debug directory, the TLS directory, the load configuration, the CLR header, the delay-load table, and the
		 *	certificate table.  Failures are not errors; whatever cannot be decoded is left empty.
		 *
		 * \param _fFile The file.
		 **/
		void								DecodeExtraDirectories( CFile &_fFile );

		/**
		 * Decodes the import directory, the delay-load import directory, and the bound import directory into m_vImportModules,
		 *	m_vImportFunctions, and m_vBoundImports.  Failures are not errors; whatever cannot be decoded is left out.
		 *
		 * \param _fFile The file.
		 **/
		void								DecodeImports( CFile &_fFile );

		/**
		 * Decodes the export directory into m_vExportEntries, m_vExportNames, and m_sExportModuleName.  Failures are not errors.
		 *
		 * \param _fFile The file.
		 **/
		void								DecodeExports( CFile &_fFile );

		/**
		 * Reads bytes at an RVA from section data or, for addresses in the headers, from the file.
		 *
		 * \param _fFile The file.
		 * \param _ui64Rva The RVA.
		 * \param _pvDst The destination.
		 * \param _ui32Size The number of bytes to read.
		 * \return Returns true if every byte was read.
		 **/
		bool								ReadRva( CFile &_fFile, uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) const;

		/**
		 * Reads a null-terminated string at an RVA.
		 *
		 * \param _fFile The file.
		 * \param _ui64Rva The RVA.
		 * \param _sResult Receives the string (without the terminator).
		 * \param _sMax The longest string to read.
		 * \return Returns true if a terminator was found within _sMax characters.
		 **/
		bool								ReadRvaString( CFile &_fFile, uint64_t _ui64Rva, std::string &_sResult, size_t _sMax ) const;

		/**
		 * Reads bytes at a file offset.
		 *
		 * \param _fFile The file.
		 * \param _ui64Offset The file offset.
		 * \param _pvDst The destination.
		 * \param _ui32Size The number of bytes to read.
		 * \return Returns true if all of the bytes were read.
		 **/
		bool								ReadFileAt( CFile &_fFile, uint64_t _ui64Offset, void * _pvDst, uint32_t _ui32Size ) const;

		/**
		 * Checks the headers and sections for errors and oddities and fills m_vFindings.
		 **/
		void								Validate();

		/**
		 * Adds a validation finding.
		 *
		 * \param _fFinding The finding.
		 * \param _fsSeverity How serious it is.
		 * \param _ui32Index A section or directory index.
		 * \param _ui64Value0 A value.
		 * \param _ui64Value1 A value.
		 **/
		void								AddFinding( MX_FINDING _fFinding, MX_FINDING_SEVERITY _fsSeverity, uint32_t _ui32Index = 0, uint64_t _ui64Value0 = 0, uint64_t _ui64Value1 = 0 );

		/**
		 * Decodes one block of a version resource and its children.
		 *
		 * \param _pui8Data The version resource.
		 * \param _sSize The size of the version resource.
		 * \param _sOffset The offset of the block.
		 * \param _sEnd The end of the parent block.
		 * \param _ui32Depth The depth of the block (0 for VS_VERSIONINFO).
		 * \param _viInfo Receives the decoded information.
		 * \return Returns the offset just past the block, or _sEnd if the block is malformed.
		 **/
		static size_t						DecodeVersionBlock( const uint8_t * _pui8Data, size_t _sSize, size_t _sOffset, size_t _sEnd, uint32_t _ui32Depth, MX_VERSION_INFO &_viInfo );

		/**
		 * Computes the Shannon entropy of a histogram.
		 *
		 * \param _pui64Counts The 256 byte counts.
		 * \param _ui64Total The total number of bytes.
		 * \return Returns the entropy in bits per byte.
		 **/
		static double						Entropy( const uint64_t * _pui64Counts, uint64_t _ui64Total );

		// Recursively advances down a directory while gathering resources.
		bool								GetAllResources( std::vector<MX_EXTRACTED_RESOURCE> &_vResult,
			const MX_IMAGE_RESOURCE_DIRECTORY * _pirdDesc, uint32_t _uiSectionIndex,
			std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY> &_vDirStack ) const;

		// Recursively advances down a directory while gathering resources.
		bool								GetAllResources( std::vector<MX_EXTRACTED_RESOURCE> &_vResult,
			const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * _pirdeEntry, uint32_t _uiSectionIndex,
			std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY> &_vDirStack ) const;

	};

}	// namespace mx
