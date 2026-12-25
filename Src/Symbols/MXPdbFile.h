#pragma once

#include "../PE/MXPeStructs.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	class CFile;

	/**
	 * Class CPdbFile
	 * \brief Reads the identity and the public, global, and procedure symbols of a program database (MSF 7.0, MSF 2.0, or Portable PDB).
	 **/
	class CPdbFile {
	public :
		// == Enumerations.
		/** Formats. */
		enum MX_FORMAT : uint32_t {
			MX_F_NONE,													/**< Not a recognized symbol file. */
			MX_F_MSF7,													/**< Native PDB 7.0 (MSF 7.00). */
			MX_F_MSF2,													/**< Native PDB 2.0 (JG). */
			MX_F_PORTABLE,												/**< Portable PDB (ECMA-335 metadata). */
		};

		/** Symbol kinds. */
		enum MX_SYMBOL_KIND : uint32_t {
			MX_SK_FUNCTION,												/**< A procedure (S_GPROC32, S_LPROC32). */
			MX_SK_DATA,													/**< Global, static, or thread-local data. */
			MX_SK_PUBLIC,												/**< A public symbol (S_PUB32). */
			MX_SK_THUNK,												/**< A thunk (S_THUNK32). */
			MX_SK_LABEL,												/**< A code label (S_LABEL32). */
			MX_SK_TOTAL
		};

		/** Limits. */
		static constexpr uint64_t										MX_MAX_STREAM = 1024ULL * 1024 * 1024;
		static constexpr size_t											MX_MAX_SYMBOLS = 20000000;
		static constexpr uint32_t										MX_MAX_STREAMS = 0x10000;


		// == Types.
		/** The identity of a symbol file. */
		struct MX_IDENTITY {
			bool														bValid = false;								/**< True if the identity was read. */
			uint32_t													ui32Format = MX_F_NONE;						/**< The format (MX_FORMAT). */
			uint8_t														ui8Guid[16] = {};							/**< The GUID (MSF 7.0 and portable). */
			uint32_t													ui32Signature = 0;							/**< The signature (MSF 2.0 and 7.0). */
			uint32_t													ui32Age = 0;								/**< The age from the PDB information stream. */
			uint32_t													ui32DbiAge = 0;								/**< The age from the DBI stream (MSF 7.0). */
			bool														bDbiAge = false;							/**< True if ui32DbiAge was read. */
			uint32_t													ui32Stamp = 0;								/**< The PDB ID stamp (portable). */
			uint64_t													ui64IdOffset = 0;							/**< The file offset of the 20-byte PDB ID (portable). */
			uint32_t													ui32Version = 0;							/**< The PDB version (such as 20000404). */
			uint16_t													ui16Machine = 0;							/**< The machine from the DBI stream. */
			uint64_t													ui64FileSize = 0;							/**< The size of the file. */
			std::wstring												wsError;									/**< Why the identity could not be read. */
		};

		/** A symbol. */
		struct MX_SYMBOL {
			uint32_t													ui32Rva = 0;								/**< The RVA. */
			uint32_t													ui32Size = 0;								/**< The size (bSizeKnown). */
			bool														bSizeKnown = false;							/**< True if the symbol record gives a size. */
			uint32_t													ui32Kind = MX_SK_PUBLIC;					/**< The kind (MX_SYMBOL_KIND). */
			bool														bCode = false;								/**< True if the symbol is code. */
			bool														bLocal = false;								/**< True for module-local (static) symbols. */
			std::string													sName;										/**< The name (UTF-8, possibly decorated). */
		};


		// == Functions.
		/**
		 * Reads only the identity of a symbol file.
		 *
		 * \param _wsPath The file.
		 * \param _iIdentity Receives the identity.
		 * \return Returns true if the identity was read.
		 **/
		static bool														ReadIdentity( const std::wstring &_wsPath, MX_IDENTITY &_iIdentity );

		/**
		 * Reads the identity and the symbols of a symbol file.
		 *
		 * \param _wsPath The file.
		 * \param _vImageSections The sections of the image, used when the PDB has no section headers.
		 * \return Returns true if the file was read.  Portable PDBs succeed with no symbols.
		 **/
		bool															Load( const std::wstring &_wsPath, const std::vector<MX_IMAGE_SECTION_HEADER> &_vImageSections );

		/**
		 * Gets the identity.
		 *
		 * \return Returns the identity.
		 **/
		const MX_IDENTITY &												Identity() const { return m_iIdentity; }

		/**
		 * Gets the symbols.
		 *
		 * \return Returns the symbols sorted by RVA.
		 **/
		const std::vector<MX_SYMBOL> &									Symbols() const { return m_vSymbols; }

		/**
		 * Gets the number of modules (compilands).
		 *
		 * \return Returns the number of modules in the DBI stream.
		 **/
		size_t															ModuleCount() const { return m_sModules; }

		/**
		 * Gets a description of any problem met while reading symbols.
		 *
		 * \return Returns the text, or an empty string.
		 **/
		const std::wstring &											Warning() const { return m_wsWarning; }

		/**
		 * Hashes a symbol file for comparison with a PDB_CHECKSUM record.
		 *
		 * \param _wsPath The file.
		 * \param _iIdentity The identity of the file (the PDB ID of a Portable PDB is hashed as zeros).
		 * \param _vDigest Receives the 32-byte SHA-256 digest.
		 * \return Returns true if the file was hashed.
		 **/
		static bool														Sha256( const std::wstring &_wsPath, const MX_IDENTITY &_iIdentity, std::vector<uint8_t> &_vDigest );

		/**
		 * Gets the name of a symbol kind.
		 *
		 * \param _ui32Kind The kind (MX_SYMBOL_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												KindName( uint32_t _ui32Kind );

		/**
		 * Gets the name of a format.
		 *
		 * \param _ui32Format The format (MX_FORMAT).
		 * \return Returns the name.
		 **/
		static std::wstring												FormatName( uint32_t _ui32Format );


	protected :
		// == Types.
		/** An open MSF 7.0 file. */
		struct MX_MSF {
			CFile *														pfFile = nullptr;							/**< The file. */
			uint64_t													ui64FileSize = 0;							/**< The file size. */
			uint32_t													ui32BlockSize = 0;							/**< The block size. */
			uint32_t													ui32NumBlocks = 0;							/**< The number of blocks. */
			std::vector<uint32_t>										vStreamSizes;								/**< The stream sizes. */
			std::vector<std::vector<uint32_t>>							vStreamBlocks;								/**< The blocks of each stream. */
		};


		// == Members.
		/** The identity. */
		MX_IDENTITY														m_iIdentity;
		/** The symbols. */
		std::vector<MX_SYMBOL>											m_vSymbols;
		/** The number of modules. */
		size_t															m_sModules = 0;
		/** A warning. */
		std::wstring													m_wsWarning;


		// == Functions.
		/**
		 * Opens an MSF 7.0 file and reads its stream directory.
		 *
		 * \param _fFile The open file.
		 * \param _mMsf Receives the directory.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the directory was read.
		 **/
		static bool														OpenMsf( CFile &_fFile, MX_MSF &_mMsf, std::wstring &_wsError );

		/**
		 * Reads a stream of an MSF 7.0 file.
		 *
		 * \param _mMsf The directory.
		 * \param _ui32Stream The stream.
		 * \param _vData Receives the bytes.
		 * \return Returns true if the stream exists and was read completely.
		 **/
		static bool														ReadStream( const MX_MSF &_mMsf, uint32_t _ui32Stream, std::vector<uint8_t> &_vData );

		/**
		 * Reads the identity from an open file.
		 *
		 * \param _fFile The open file.
		 * \param _iIdentity Receives the identity.
		 * \param _pmMsf If not nullptr and the file is MSF 7.0, receives the directory.
		 * \return Returns true if the identity was read.
		 **/
		static bool														ReadIdentity( CFile &_fFile, MX_IDENTITY &_iIdentity, MX_MSF * _pmMsf );

		/**
		 * Reads a Portable PDB identity.
		 *
		 * \param _fFile The open file.
		 * \param _iIdentity Receives the identity.
		 * \return Returns true if the #Pdb stream was found.
		 **/
		static bool														ReadPortableIdentity( CFile &_fFile, MX_IDENTITY &_iIdentity );

		/**
		 * Reads an MSF 2.0 identity.
		 *
		 * \param _fFile The open file.
		 * \param _iIdentity Receives the identity.
		 * \return Returns true if the identity was read.
		 **/
		static bool														ReadMsf2Identity( CFile &_fFile, MX_IDENTITY &_iIdentity );

		/**
		 * Reads symbol records.
		 *
		 * \param _vData The stream.
		 * \param _sStart The first record.
		 * \param _sEnd The end of the records.
		 * \param _bModule True for a module stream (procedures and locals), false for the symbol-record stream.
		 * \param _vSections The sections used to convert segment:offset pairs.
		 * \param _vOmap The OMAP_FROM_SRC table, or empty.
		 **/
		void															ReadRecords( const std::vector<uint8_t> &_vData, size_t _sStart, size_t _sEnd, bool _bModule,
			const std::vector<MX_IMAGE_SECTION_HEADER> &_vSections, const std::vector<std::pair<uint32_t, uint32_t>> &_vOmap );

		/**
		 * Reads bytes at a file offset.
		 *
		 * \param _fFile The file.
		 * \param _ui64Offset The offset.
		 * \param _pvDst Receives the bytes.
		 * \param _ui32Size The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		static bool														ReadAt( CFile &_fFile, uint64_t _ui64Offset, void * _pvDst, uint32_t _ui32Size );

		/**
		 * Reads a little-endian 32-bit value.
		 *
		 * \param _pui8Data The bytes.
		 * \return Returns the value.
		 **/
		static uint32_t													U32( const uint8_t * _pui8Data ) { return uint32_t( _pui8Data[0] ) | (uint32_t( _pui8Data[1] ) << 8) | (uint32_t( _pui8Data[2] ) << 16) | (uint32_t( _pui8Data[3] ) << 24); }

		/**
		 * Reads a little-endian 16-bit value.
		 *
		 * \param _pui8Data The bytes.
		 * \return Returns the value.
		 **/
		static uint16_t													U16( const uint8_t * _pui8Data ) { return uint16_t( _pui8Data[0] | (_pui8Data[1] << 8) ); }
	};

}	// namespace mx
