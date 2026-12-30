#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmPeImage.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmNativeSource
	 * \brief The memory of a running Windows process, one space for each loaded module (the EXE first, then the DLLs by address).
	 *
	 * Each module's own headers in memory give its instruction set, entry point, exports, imports, TLS callbacks, and (64-bit) the
	 *	functions of its exception directory.  The import slots are read as the loader filled them, so the export each one points to
	 *	(in whatever module) is named, as KERNEL32.ExitProcess.
	 *
	 * The process is reached through CAccess, so the source does not depend on how memory is read.
	 **/
	class CDisasmNativeSource : public CDisasmSource {
	public :
		// == Types.
		/** A loaded module. */
		struct MX_MODULE {
			CSecureWString													swsName;												/**< The file name (KERNEL32.DLL). */
			CSecureWString													swsPath;												/**< The full path. */
			uint64_t														ui64Base = 0;											/**< The address it is loaded at. */
			uint64_t														ui64Size = 0;											/**< The size of its image. */
		};

		/**
		 * Class CAccess
		 * \brief What the source needs from a process.
		 **/
		class CAccess {
		public :
			virtual ~CAccess() {}


			// == Functions.
			/**
			 * Determines whether the process can still be read.
			 *
			 * \return Returns true if a process is open for reading.
			 **/
			virtual bool													Attached() const = 0;

			/**
			 * Gets the ID of the process.
			 *
			 * \return Returns the ID.
			 **/
			virtual uint32_t												ProcessId() const = 0;

			/**
			 * Determines whether the process is 32-bit.
			 *
			 * \return Returns true for a 32-bit process.
			 **/
			virtual bool													Is32Bit() const = 0;

			/**
			 * Gets the name of the process (its file name).
			 *
			 * \return Returns the name.
			 **/
			virtual CSecureWString											Name() const = 0;

			/**
			 * Gets the address of the main module (the EXE).
			 *
			 * \return Returns the address, or 0 if it is not known.
			 **/
			virtual uint64_t												MainModuleBase() const = 0;

			/**
			 * Lists the loaded modules.
			 *
			 * \param _vModules Receives the modules.
			 * \return Returns false if the modules could not be listed.
			 **/
			virtual bool													Modules( std::vector<MX_MODULE> &_vModules ) const = 0;

			/**
			 * Reads memory.
			 *
			 * \param _ui64Address The first address.
			 * \param _pui8Dst Receives the bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns the number of bytes read from the start (fewer at the first page that cannot be read).
			 **/
			virtual size_t													Read( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const = 0;

			/**
			 * Determines whether memory can be written.
			 *
			 * \return Returns true if Write() can work.
			 **/
			virtual bool													Writable() const { return false; }

			/**
			 * Writes memory (making read-only pages writable for the moment if needed).
			 *
			 * \param _ui64Address The first address.
			 * \param _pui8Src The bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns the number of bytes written from the start.
			 **/
			virtual size_t													Write( uint64_t /*_ui64Address*/, const uint8_t * /*_pui8Src*/, size_t /*_sSize*/ ) { return 0; }
		};

		CDisasmNativeSource( std::unique_ptr<CAccess> _upAccess );
		virtual ~CDisasmNativeSource();


		// == Functions.
		/**
		 * Gets the number of address spaces.
		 *
		 * \return Returns the number of modules.
		 **/
		virtual size_t														Spaces() const override { return m_vModules.size(); }

		/**
		 * Gets an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _sSpaceInfo Receives the space.
		 * \return Returns false if _sSpace is invalid.
		 **/
		virtual bool														Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes from a module.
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
		 * \return Returns MX_PT_MEMORY if the process can be written.
		 **/
		virtual uint8_t														PatchTarget( size_t _sSpace ) const override { return (_sSpace < m_vModules.size() && m_upAccess && m_upAccess->Writable()) ? uint8_t( MX_PT_MEMORY ) : uint8_t( MX_PT_NONE ); }

		/**
		 * Writes the memory of the process.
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
		 * \return Returns the name of the process.
		 **/
		virtual CSecureWString												Name() const override { return m_swsName; }

		/**
		 * Determines whether the bytes can change while viewed.
		 *
		 * \return Returns true.
		 **/
		virtual bool														Live() const override { return true; }

		/**
		 * Lists the modules again (at most about once a second).
		 *
		 * \return Returns true if modules were loaded or unloaded, or the process can no longer be read.
		 **/
		virtual bool														Refresh() override;

		/**
		 * Gets the names known in a module: its own symbols and the exports its import slots point to.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void														Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const override;

		/**
		 * Gets the segments of a module: its headers and its sections.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSegments Receives the segments, sorted by address.
		 **/
		virtual void														Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const override;

		/**
		 * Gets what a module imports.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vImports Receives the imports, sorted by the address of their slots.
		 **/
		virtual void														Imports( size_t _sSpace, std::vector<MX_IMPORT_INFO> &_vImports ) const override;

		/**
		 * Gets what a module exports.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vExports Receives the exports, sorted by address.
		 **/
		virtual void														Exports( size_t _sSpace, std::vector<MX_EXPORT_INFO> &_vExports ) const override;

		/**
		 * Gets a module.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the module, or nullptr.
		 **/
		const MX_MODULE *													Module( size_t _sSpace ) const { return _sSpace < m_vModules.size() ? &m_vModules[_sSpace].mModule : nullptr; }

		/**
		 * Gets the ID of the process.
		 *
		 * \return Returns the ID.
		 **/
		uint32_t															ProcessId() const { return m_upAccess ? m_upAccess->ProcessId() : 0; }

		/**
		 * Determines whether the process is 32-bit.
		 *
		 * \return Returns true for a 32-bit process.
		 **/
		bool																Is32Bit() const { return m_b32; }

		/**
		 * Lists the modules (done when the source is made and by Refresh()).
		 *
		 * \return Returns true if the list changed.
		 **/
		bool																ReadModules();


	protected :
		// == Types.
		/** A module and what was read from its headers. */
		struct MX_MODULE_INFO {
			MX_MODULE														mModule;												/**< The module. */
			uint32_t														ui32Region = 0;											/**< The number that stays with the module while it is loaded. */
			uint32_t														ui32Architecture = MX_DA_UNKNOWN;						/**< Its instruction set. */
			bool															bHeaders = false;										/**< True if its headers could be read. */
			CDisasmPeImage::MX_HEADERS										hHeaders;												/**< Its headers. */
			mutable bool													bParsed = false;										/**< True once its symbols, imports, and exports were read. */
			mutable std::vector<MX_SYMBOL>									vSymbols;												/**< Its own symbols. */
			mutable std::vector<CDisasmPeImage::MX_IMPORT>					vImports;												/**< Its import slots. */
			mutable std::map<uint64_t, CSecureWString>						mExports;												/**< Its exports, by address. */
			mutable std::vector<CDisasmPeImage::MX_EXPORT>					vExports;												/**< Its exports, as the directory lists them. */
		};

		/**
		 * Class CModuleImage
		 * \brief A module in the memory of the process, read as a PE image.
		 **/
		class CModuleImage : public CDisasmPeImage {
		public :
			CModuleImage( const CAccess &_aAccess, const MX_MODULE &_mModule ) :
				m_aAccess( _aAccess ),
				m_mModule( _mModule ) {
			}


			// == Functions.
			/**
			 * Reads bytes at an address relative to the base of the module.
			 *
			 * \param _ui64Rva The relative address.
			 * \param _pui8Dst Receives the bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns the number of bytes read from the start.
			 **/
			virtual size_t													ReadRva( uint64_t _ui64Rva, uint8_t * _pui8Dst, size_t _sSize ) const override;

			/**
			 * Determines whether the image was loaded by Windows.
			 *
			 * \return Returns true.
			 **/
			virtual bool													Loaded() const override { return true; }


		protected :
			// == Members.
			/** The process. */
			const CAccess &													m_aAccess;
			/** The module. */
			MX_MODULE														m_mModule;
		};


		// == Members.
		/** The process. */
		std::unique_ptr<CAccess>											m_upAccess;
		/** The modules (the EXE first, then the others by address). */
		std::vector<MX_MODULE_INFO>											m_vModules;
		/** The name of the process. */
		CSecureWString														m_swsName;
		/** The next region number to give a module. */
		uint32_t															m_ui32NextRegion = 1;
		/** True for a 32-bit process. */
		bool																m_b32 = false;
		/** The time of the last listing of the modules, in milliseconds. */
		uint64_t															m_ui64LastList = 0;


		// == Functions.
		/**
		 * Reads the symbols, imports, and exports of a module (once).
		 *
		 * \param _miModule The module.
		 **/
		void																Parse( const MX_MODULE_INFO &_miModule ) const;

		/**
		 * Finds the module that holds an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the module, or SIZE_MAX.
		 **/
		size_t																ModuleAt( uint64_t _ui64Address ) const;

		/**
		 * Gets the name of an export of any module (Module.Export).
		 *
		 * \param _ui64Address The address.
		 * \param _swsName Receives the name.
		 * \return Returns true if the address is an export.
		 **/
		bool																ExportName( uint64_t _ui64Address, CSecureWString &_swsName ) const;

		/**
		 * Gets the time in milliseconds.
		 *
		 * \return Returns a steady time.
		 **/
		static uint64_t														NowMs();
	};

}	// namespace mx
