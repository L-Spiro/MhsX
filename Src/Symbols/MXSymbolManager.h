#pragma once

#include "MXPdbFile.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace mx {

	/**
	 * Class CSymbolManager
	 * \brief The suite-wide symbol service: settings, symbol-file searches, identity validation, and the symbols loaded for each image.
	 *
	 * Symbols loaded by any part of MHS X are kept here, keyed by image path, so every tool can resolve addresses without loading the PDB again.
	 **/
	class CSymbolManager {
	public :
		// == Enumerations.
		/** Where a candidate was found. */
		enum MX_SOURCE : uint32_t {
			MX_SRC_IMAGE_DIR,											/**< The folder of the image. */
			MX_SRC_LOCAL_PATH,											/**< A configured local folder. */
			MX_SRC_CACHE,												/**< The symbol cache. */
			MX_SRC_RECORDED,											/**< The path recorded in the CodeView record. */
			MX_SRC_SERVER,												/**< Downloaded from a symbol server. */
			MX_SRC_EMBEDDED,											/**< Embedded in the image. */
			MX_SRC_BROWSED,												/**< Chosen by the user. */
		};

		/** Which sources a search uses. */
		enum MX_SEARCH_SOURCES : uint32_t {
			MX_SS_LOCAL,												/**< The image folder, configured local folders, and the cache. */
			MX_SS_RECORDED,												/**< The recorded build path. */
			MX_SS_SERVERS,												/**< Configured servers (through the cache). */
			MX_SS_ALL,													/**< Every source, in order. */
		};

		/** Identity results. */
		enum MX_MATCH : uint32_t {
			MX_M_MATCH,													/**< The identity matches. */
			MX_M_MISMATCH,												/**< The file is a symbol file for a different build. */
			MX_M_CHECKSUM,												/**< The identity matches but the checksum does not. */
			MX_M_WRONG_FORMAT,											/**< The file is a different kind of symbol file. */
			MX_M_UNREADABLE,											/**< The file is not a readable symbol file. */
		};

		/** Checksum policies. */
		enum MX_CHECKSUM_MODE : uint32_t {
			MX_CM_IGNORE,												/**< Do not verify checksums. */
			MX_CM_WARN,													/**< Verify; allow loading with a warning on mismatch. */
			MX_CM_REQUIRE,												/**< Verify; reject on mismatch. */
		};


		// == Types.
		/** Symbol settings (saved with the other settings of MHS X). */
		struct MX_SETTINGS {
			std::vector<std::wstring>									vSearchPaths;								/**< Local folders, searched in order. */
			std::wstring												wsCacheDir;									/**< The cache folder (empty for the default). */
			bool														bMicrosoftServer = true;					/**< True to use the Microsoft public symbol server. */
			std::vector<std::wstring>									vServers;									/**< Other servers, in order. */
			std::wstring												wsPrivateServer;							/**< An optional private server, tried last. */
			bool														bAutoLoad = false;							/**< True to load matching local symbols when a file opens. */
			bool														bOffline = false;							/**< True to never contact servers. */
			uint32_t													ui32CacheLimitMb = 4096;					/**< The largest cache, in MiB. */
			uint32_t													ui32TimeoutSec = 30;						/**< The network timeout, in seconds. */
			uint32_t													ui32ChecksumMode = MX_CM_WARN;				/**< The checksum policy (MX_CHECKSUM_MODE). */
		};

		/** The identity an image expects. */
		struct MX_EXPECTED {
			std::wstring												wsImagePath;								/**< The image. */
			uint32_t													ui32Format = CPdbFile::MX_F_NONE;			/**< The expected format (CPdbFile::MX_FORMAT). */
			uint8_t														ui8Guid[16] = {};							/**< The GUID (RSDS and portable). */
			uint32_t													ui32Signature = 0;							/**< The signature (NB10). */
			uint32_t													ui32Age = 0;								/**< The age. */
			uint32_t													ui32Stamp = 0;								/**< The stamp (portable). */
			std::wstring												wsPdbName;									/**< The PDB file name. */
			std::wstring												wsRecordedPath;								/**< The recorded path. */
			std::wstring												wsKey;										/**< The symbol-store key. */
			std::string													sChecksumAlgorithm;							/**< The checksum algorithm, or empty. */
			std::vector<uint8_t>										vChecksum;									/**< The expected digest, or empty. */
		};

		/** A candidate symbol file. */
		struct MX_CANDIDATE {
			std::wstring												wsPath;										/**< The file. */
			uint32_t													ui32Source = MX_SRC_IMAGE_DIR;				/**< Where it was found (MX_SOURCE). */
			std::wstring												wsSourceText;								/**< The folder or server it came from. */
			CPdbFile::MX_IDENTITY										iIdentity;									/**< Its identity. */
			uint32_t													ui32Match = MX_M_UNREADABLE;				/**< The result (MX_MATCH). */
			bool														bGuid = false;								/**< True if the GUID or signature matches. */
			bool														bAge = false;								/**< True if the age (or portable stamp) matches. */
			bool														bChecksumChecked = false;					/**< True if the checksum was verified. */
			bool														bChecksumMatch = false;						/**< True if the checksum matches. */
			bool														bLoadable = false;							/**< True if the settings allow loading it. */
			std::wstring												wsDetails;									/**< A description of the result. */
		};

		/** The state of a search, shared with its worker thread. */
		struct MX_SEARCH_STATE {
			std::atomic<bool>											bDone = false;								/**< True when the search has finished. */
			std::atomic<bool>											bCancel = false;							/**< Set to stop the search. */
			std::mutex													mLock;										/**< Guards the members below. */
			std::vector<MX_CANDIDATE>									vCandidates;								/**< The candidates found. */
			std::vector<std::wstring>									vLog;										/**< What was searched. */
			std::wstring												wsStatus;									/**< The current activity. */
		};

		/** Symbols loaded for an image. */
		struct MX_SYMBOL_SET {
			std::wstring												wsImagePath;								/**< The image. */
			std::wstring												wsPdbPath;									/**< The symbol file. */
			uint32_t													ui32Source = MX_SRC_IMAGE_DIR;				/**< Where the file was found (MX_SOURCE). */
			CPdbFile::MX_IDENTITY										iIdentity;									/**< The identity of the symbol file. */
			std::vector<CPdbFile::MX_SYMBOL>							vSymbols;									/**< The symbols, sorted by RVA. */
			size_t														sModules = 0;								/**< The number of modules. */
			std::wstring												wsWarning;									/**< A note about the symbols. */
			bool														bChecksumWarning = false;					/**< True if the file was loaded despite a checksum mismatch. */


			// == Functions.
			/**
			 * Finds the symbol that contains or precedes an RVA.
			 *
			 * \param _ui32Rva The RVA.
			 * \param _ui32Displacement Receives the distance from the symbol.
			 * \param _bExactOnly If true, only a symbol that starts at the RVA or whose known size covers it is returned.
			 * \return Returns the symbol, or nullptr.
			 **/
			const CPdbFile::MX_SYMBOL *									Find( uint32_t _ui32Rva, uint32_t &_ui32Displacement, bool _bExactOnly ) const;
		};


		// == Functions.
		/**
		 * Gets the service.
		 *
		 * \return Returns the single instance.
		 **/
		static CSymbolManager &											Instance();

		/**
		 * Stops every search and waits for the worker threads.  Call before the program exits.
		 **/
		void															Shutdown();

		/**
		 * Gets the settings.  Call from the user-interface thread only.
		 *
		 * \return Returns the settings.
		 **/
		MX_SETTINGS &													Settings() { return m_sSettings; }

		/**
		 * Gets the cache folder in effect.
		 *
		 * \return Returns the configured folder, or the default.
		 **/
		std::wstring													CacheDir() const;

		/**
		 * Gets the servers in effect, in search order.
		 *
		 * \return Returns the server URLs.
		 **/
		std::vector<std::wstring>										Servers() const;

		/**
		 * Starts a search on a worker thread.
		 *
		 * \param _eExpected The expected identity.
		 * \param _ui32Sources The sources (MX_SEARCH_SOURCES).
		 * \return Returns the state to poll, or nullptr if the thread could not start.
		 **/
		std::shared_ptr<MX_SEARCH_STATE>								BeginSearch( const MX_EXPECTED &_eExpected, uint32_t _ui32Sources );

		/**
		 * Examines a file and compares its identity with the expected identity.
		 *
		 * \param _wsPath The file.
		 * \param _ui32Source Where it was found (MX_SOURCE).
		 * \param _wsSourceText The folder or server.
		 * \param _eExpected The expected identity.
		 * \param _ui32ChecksumMode The checksum policy (MX_CHECKSUM_MODE).
		 * \return Returns the candidate.
		 **/
		static MX_CANDIDATE												Examine( const std::wstring &_wsPath, uint32_t _ui32Source, const std::wstring &_wsSourceText, const MX_EXPECTED &_eExpected, uint32_t _ui32ChecksumMode );

		/**
		 * Loads the symbols of a candidate for an image.  Fails if the candidate is not loadable.
		 *
		 * \param _cCandidate The candidate.
		 * \param _wsImagePath The image.
		 * \param _vSections The sections of the image.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the symbols were loaded.
		 **/
		bool															Load( const MX_CANDIDATE &_cCandidate, const std::wstring &_wsImagePath, const std::vector<MX_IMAGE_SECTION_HEADER> &_vSections, std::wstring &_wsError );

		/**
		 * Registers an embedded symbol file (with no native symbols) for an image.
		 *
		 * \param _wsImagePath The image.
		 * \param _iIdentity The identity of the embedded file.
		 **/
		void															LoadEmbedded( const std::wstring &_wsImagePath, const CPdbFile::MX_IDENTITY &_iIdentity );

		/**
		 * Releases the symbols of an image.
		 *
		 * \param _wsImagePath The image.
		 * \return Returns true if symbols were loaded.
		 **/
		bool															Unload( const std::wstring &_wsImagePath );

		/**
		 * Gets the symbols of an image.
		 *
		 * \param _wsImagePath The image.
		 * \return Returns the symbols, or nullptr.
		 **/
		std::shared_ptr<const MX_SYMBOL_SET>							Find( const std::wstring &_wsImagePath ) const;

		/**
		 * Resolves an RVA in an image to a symbol name.
		 *
		 * \param _wsImagePath The image.
		 * \param _ui32Rva The RVA.
		 * \param _sName Receives the name.
		 * \param _ui32Displacement Receives the distance from the symbol.
		 * \return Returns true if a symbol contains the RVA.
		 **/
		bool															Resolve( const std::wstring &_wsImagePath, uint32_t _ui32Rva, std::string &_sName, uint32_t &_ui32Displacement ) const;

		/**
		 * Adds a function called (on the user-interface thread) when the symbols of an image are loaded or released.
		 *
		 * \param _fFunc The function (image path).
		 * \return Returns an ID for RemoveListener().
		 **/
		size_t															AddListener( const std::function<void ( const std::wstring & )> &_fFunc );

		/**
		 * Removes a listener.
		 *
		 * \param _sId The ID from AddListener().
		 **/
		void															RemoveListener( size_t _sId );

		/**
		 * Gets the name of a source.
		 *
		 * \param _ui32Source The source (MX_SOURCE).
		 * \return Returns the name.
		 **/
		static std::wstring												SourceName( uint32_t _ui32Source );

		/**
		 * Gets the name of a match result.
		 *
		 * \param _ui32Match The result (MX_MATCH).
		 * \return Returns the name.
		 **/
		static std::wstring												MatchName( uint32_t _ui32Match );

		/**
		 * Normalizes a path for use as a key (lowercase, backslashes).
		 *
		 * \param _wsPath The path.
		 * \return Returns the key.
		 **/
		static std::wstring												Key( const std::wstring &_wsPath );

		/**
		 * Joins two path parts.
		 *
		 * \param _wsLeft The folder.
		 * \param _wsRight The name.
		 * \return Returns the path.
		 **/
		static std::wstring												Join( const std::wstring &_wsLeft, const std::wstring &_wsRight );


	protected :
		// == Members.
		/** The settings. */
		MX_SETTINGS														m_sSettings;
		/** Guards m_mSets, m_vThreads, and m_vSearches. */
		mutable std::mutex												m_mLock;
		/** Loaded symbols by image key. */
		std::map<std::wstring, std::shared_ptr<const MX_SYMBOL_SET>>	m_mSets;
		/** Worker threads. */
		std::vector<std::thread>										m_vThreads;
		/** Searches that may still be running. */
		std::vector<std::weak_ptr<MX_SEARCH_STATE>>						m_vSearches;
		/** Listeners. */
		std::vector<std::pair<size_t, std::function<void ( const std::wstring & )>>>
																		m_vListeners;
		/** The next listener ID. */
		size_t															m_sNextListener = 1;


		// == Functions.
		/**
		 * Runs a search (on a worker thread).
		 *
		 * \param _pssState The shared state.
		 * \param _eExpected The expected identity.
		 * \param _ui32Sources The sources (MX_SEARCH_SOURCES).
		 * \param _sSettings A copy of the settings.
		 * \param _wsCache The cache folder.
		 * \param _vServers The servers.
		 **/
		static void														RunSearch( std::shared_ptr<MX_SEARCH_STATE> _pssState, MX_EXPECTED _eExpected, uint32_t _ui32Sources, MX_SETTINGS _sSettings,
			std::wstring _wsCache, std::vector<std::wstring> _vServers );

		/**
		 * Calls the listeners.
		 *
		 * \param _wsImagePath The image.
		 **/
		void															Notify( const std::wstring &_wsImagePath );

		/**
		 * Determines whether a file exists.
		 *
		 * \param _wsPath The path.
		 * \return Returns true if the path is a regular file.
		 **/
		static bool														FileExists( const std::wstring &_wsPath );

		/**
		 * Determines whether a path names a network location.
		 *
		 * \param _wsPath The path.
		 * \return Returns true for UNC paths and URLs.
		 **/
		static bool														IsNetworkPath( const std::wstring &_wsPath );

		/**
		 * Gets the size of a folder tree.
		 *
		 * \param _wsDir The folder.
		 * \return Returns the total size of its files.
		 **/
		static uint64_t													DirectorySize( const std::wstring &_wsDir );
	};

}	// namespace mx
