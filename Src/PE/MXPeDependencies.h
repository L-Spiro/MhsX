#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mx {

	/**
	 * The static dependency-resolution engine used by the Dependencies page.  It resolves imported module names against a modeled
	 *	environment (API sets, Known DLLs, and a directory search order), inspects each candidate with the PE parser (it never loads or
	 *	runs them), checks the required exports (following forwarders), and builds a graph that supports cycles.  Parsed modules are
	 *	cached and re-parsed only when their size or modification time changes.  One instance must be used by one thread at a time.
	 **/
	class CPeDependencies {
	public :
		// == Enumerations.
		/** The status of a dependency. */
		enum MX_STATUS : uint32_t {
			MX_S_ROOT,													/**< The analyzed document. */
			MX_S_RESOLVED,												/**< Located, compatible, and every required symbol was found. */
			MX_S_MISSING_MODULE,										/**< No candidate was located. */
			MX_S_WRONG_MACHINE,											/**< Only candidates for another processor were located. */
			MX_S_MISSING_SYMBOLS,										/**< Located, but one or more required exports are missing. */
			MX_S_APISET_MAPPED,											/**< An API set contract mapped to a host module. */
			MX_S_APISET_UNRESOLVED,										/**< An API set contract with no mapping or no host. */
			MX_S_INVALID_IMAGE,											/**< Only candidates that are not valid PE images were located. */
			MX_S_ACCESS_DENIED,											/**< Only candidates that could not be opened were located. */
			MX_S_INCOMPLETE,											/**< The analysis stopped before this module was examined. */
		};

		/** The relationship through which a dependency was introduced. */
		enum MX_RELATION : uint32_t {
			MX_R_ROOT,													/**< The analyzed document. */
			MX_R_NORMAL,												/**< A standard import descriptor. */
			MX_R_DELAY,													/**< A delay-load import descriptor. */
			MX_R_FORWARDER,												/**< A forwarded export. */
			MX_R_APISET_HOST,											/**< The host of an API set contract. */
		};

		/** The kind of a dependency identity. */
		enum MX_NODE_KIND : uint32_t {
			MX_NK_PHYSICAL,												/**< A file (located, possibly incompatible). */
			MX_NK_MISSING,												/**< A requested name with no usable file. */
			MX_NK_APISET,												/**< A logical API set contract. */
		};

		/** The result of checking a required symbol. */
		enum MX_SYMBOL_RESULT : uint32_t {
			MX_SR_FOUND,												/**< The export exists. */
			MX_SR_MISSING,												/**< The export does not exist. */
			MX_SR_FORWARDED,											/**< The export forwards to another module. */
			MX_SR_HOST_MAPPED,											/**< The contract mapped to a host that exports the symbol. */
			MX_SR_NOT_CHECKED,											/**< The module is unavailable or incompatible. */
		};

		/** The places a module is looked for. */
		enum MX_SOURCE : uint32_t {
			MX_SRC_APISET,												/**< The API set schema. */
			MX_SRC_KNOWN_DLLS,											/**< The Known DLLs list. */
			MX_SRC_APP_DIR,												/**< The application directory. */
			MX_SRC_SYSTEM_DIR,											/**< The system directory. */
			MX_SRC_SYSTEM16_DIR,										/**< The 16-bit system directory. */
			MX_SRC_WINDOWS_DIR,											/**< The Windows directory. */
			MX_SRC_EXTRA_DIR,											/**< An additional search directory. */
			MX_SRC_PATH,												/**< A directory from PATH. */
			MX_SRC_DIRECT,												/**< A full path written in the import. */
			MX_SRC_NONE,												/**< Not located. */
		};

		/** The outcome of one resolution step. */
		enum MX_OUTCOME : uint32_t {
			MX_O_NO_MAPPING,											/**< No mapping or entry applies. */
			MX_O_NOT_FOUND,												/**< The candidate does not exist. */
			MX_O_ACCEPTED,												/**< The candidate was found and accepted. */
			MX_O_ACCESS_DENIED,											/**< The candidate could not be opened. */
			MX_O_INVALID_IMAGE,											/**< The candidate is not a valid PE image. */
			MX_O_MACHINE_MISMATCH,										/**< The candidate is for another processor (skipped). */
			MX_O_APISET_MAPPED,											/**< The contract mapped to a host. */
			MX_O_APISET_NO_HOST,										/**< The contract exists but has no host. */
			MX_O_UNSUPPORTED,											/**< The schema format is not supported. */
			MX_O_INCOMPLETE,											/**< The step was not performed. */
		};


		// == Types.
		/** A target environment. */
		struct MX_ENVIRONMENT {
			CSecureWString												swsName;									/**< The name of the profile. */
			uint16_t													ui16Machine = 0;							/**< The target machine, or 0 for the machine of the analyzed file. */
			std::wstring												wsAppDir;									/**< The application directory, or empty for the analyzed file's directory. */
			std::wstring												wsSystemDir;								/**< The system directory, or empty to use this computer's (for the target machine). */
			std::wstring												wsWindowsDir;								/**< The Windows directory, or empty to use this computer's. */
			std::vector<std::wstring>									vExtraDirs;									/**< Additional search directories, searched after the Windows directory. */
			bool														bKnownDlls = true;							/**< If true, the Known DLLs list of this computer is used. */
			bool														bPath = true;								/**< If true, the directories in this computer's PATH are searched last. */
			bool														bSystemDirs = true;							/**< If true, the system and Windows directories are searched. */
			std::wstring												wsApiSetSchema;								/**< The API set schema DLL, or empty for apisetschema.dll in the system directory. */
		};

		/** A step of the resolution of a module. */
		struct MX_TRACE_STEP {
			uint32_t													ui32Source = MX_SRC_NONE;					/**< The source examined (MX_SOURCE). */
			std::wstring												wsCandidate;								/**< The candidate path or mapping. */
			uint32_t													ui32Outcome = MX_O_NO_MAPPING;				/**< The outcome (MX_OUTCOME). */
			uint16_t													ui16Machine = 0;							/**< The machine of the candidate, when it was examined. */
		};

		/** A required symbol and its check. */
		struct MX_SYMBOL {
			std::string													sName;										/**< The name (named imports). */
			uint16_t													ui16Ordinal = 0;							/**< The ordinal (ordinal imports). */
			bool														bByOrdinal = false;							/**< True if the symbol is imported by ordinal. */
			uint32_t													ui32Result = MX_SR_NOT_CHECKED;				/**< The result (MX_SYMBOL_RESULT). */
			std::string													sDetail;									/**< The forwarder chain or host, when applicable. */
			bool														bSatisfied = false;							/**< True if the symbol was finally found. */
		};

		/** A dependency identity. */
		struct MX_NODE {
			uint32_t													ui32Kind = MX_NK_MISSING;					/**< The kind (MX_NODE_KIND). */
			uint32_t													ui32Status = MX_S_MISSING_MODULE;			/**< The status (MX_STATUS). */
			std::string													sName;										/**< The name as first requested. */
			std::wstring												wsPath;										/**< The located file (or the incompatible candidate). */
			uint16_t													ui16Machine = 0;							/**< The machine of the file. */
			std::wstring												wsVersion;									/**< The file version. */
			uint32_t													ui32Source = MX_SRC_NONE;					/**< Where the file was located (MX_SOURCE). */
			std::vector<MX_TRACE_STEP>									vTrace;										/**< The resolution steps. */
			std::string													sApiSetHost;								/**< The host of an API set contract. */
			std::vector<size_t>											vOut;										/**< The edges to the modules this one requires. */
			std::vector<size_t>											vIn;										/**< The edges from the modules that require this one. */
			bool														bMissingSymbols = false;					/**< True if an incoming edge requires a symbol that was not found. */
		};

		/** A dependency relationship. */
		struct MX_EDGE {
			size_t														sFrom = 0;									/**< The requesting node. */
			size_t														sTo = 0;									/**< The required node. */
			uint32_t													ui32Relation = MX_R_NORMAL;					/**< The relationship (MX_RELATION). */
			std::string													sName;										/**< The module name as written by the requester. */
			std::vector<MX_SYMBOL>										vSymbols;									/**< The symbols required through this relationship. */
			uint32_t													ui32Descriptor = 0xFFFFFFFF;				/**< The index in the requester's CPeObject::ImportModules(), or 0xFFFFFFFF. */
			uint32_t													ui32Missing = 0;							/**< The number of symbols that were not found. */
		};

		/** The result of an analysis. */
		struct MX_RESULT {
			std::vector<MX_NODE>										vNodes;										/**< The dependency identities (node 0 is the analyzed document). */
			std::vector<MX_EDGE>										vEdges;										/**< The relationships. */
			uint16_t													ui16Machine = 0;							/**< The required machine. */
			size_t														sDirect = 0;								/**< The number of direct dependencies. */
			size_t														sProblems = 0;								/**< The number of identities with problems. */
			size_t														sApiSets = 0;								/**< The number of API set contracts. */
			bool														bCancelled = false;							/**< True if the analysis was cancelled. */
			bool														bTruncated = false;							/**< True if the analysis stopped at its size limit. */
			std::wstring												wsAppDir;									/**< The application directory used. */
			std::wstring												wsSystemDir;								/**< The system directory used. */
			std::wstring												wsApiSetSchema;								/**< The API set schema used. */
			uint32_t													ui32ApiSetVersion = 0;						/**< The version of the schema, or 0 if it could not be read. */
		};


		// == Functions.
		/**
		 * Analyzes the dependencies of a file.
		 *
		 * \param _wsRoot The file to analyze.
		 * \param _eEnv The target environment.
		 * \param _bIncludeDelay If true, delay-load imports are followed.
		 * \param _abCancel Set to true (from any thread) to stop the analysis.
		 * \param _rResult Receives the result.
		 * \return Returns false if the file could not be analyzed or the analysis was cancelled.
		 **/
		bool															Analyze( const std::wstring &_wsRoot, const MX_ENVIRONMENT &_eEnv, bool _bIncludeDelay,
			const std::atomic<bool> &_abCancel, MX_RESULT &_rResult );

		/**
		 * Gets the shared list of environment profiles (created with defaults on first use).  Use only from the UI thread.
		 *
		 * \return Returns the profiles.
		 **/
		static std::vector<MX_ENVIRONMENT> &							Profiles();

		/**
		 * Determines whether a status is a problem.
		 *
		 * \param _ui32Status The status (MX_STATUS).
		 * \return Returns true for missing modules, wrong machines, missing symbols, unresolved API sets, invalid images, denied access, and incomplete analysis.
		 **/
		static bool														IsProblem( uint32_t _ui32Status );

		/**
		 * Determines whether a module name is an API set contract.
		 *
		 * \param _sName The name.
		 * \return Returns true if the name begins with api- or ext-.
		 **/
		static bool														IsApiSetName( const std::string &_sName );


	protected :
		// == Types.
		/** A module request found in an import table. */
		struct MX_IMPORT_REQ {
			std::string													sDll;										/**< The module name. */
			bool														bDelay = false;								/**< True for a delay-load descriptor. */
			uint32_t													ui32Descriptor = 0;							/**< The index in CPeObject::ImportModules(). */
			std::vector<MX_SYMBOL>										vSymbols;									/**< The symbols. */
		};

		/** What the analysis keeps from a parsed module. */
		struct MX_MODULE_INFO {
			uint32_t													ui32Error = 0;								/**< 0, MX_O_ACCESS_DENIED, or MX_O_INVALID_IMAGE. */
			uint16_t													ui16Machine = 0;							/**< The machine. */
			std::wstring												wsVersion;									/**< The file version. */
			uint32_t													ui32Base = 0;								/**< The ordinal base. */
			std::vector<uint8_t>										vUsed;										/**< For each EAT entry, 1 if it is not zero. */
			std::vector<std::string>									vForwarders;								/**< For each EAT entry, its forwarder string or an empty string. */
			std::unordered_map<std::string, uint32_t>					mNames;										/**< The EAT index of each exported name. */
			std::vector<MX_IMPORT_REQ>									vImports;									/**< The module requests. */
			uint64_t													ui64Size = 0;								/**< The size of the file when it was parsed. */
			int64_t														i64Time = 0;								/**< The modification time of the file when it was parsed. */
		};

		/** An API set contract from the schema. */
		struct MX_APISET {
			std::wstring												wsName;										/**< The full name of the contract. */
			std::wstring												wsDefaultHost;								/**< The default host, or empty. */
			std::vector<std::pair<std::wstring, std::wstring>>			vImporterHosts;								/**< Hosts for specific importing modules. */
		};


		// == Members.
		/** Parsed modules by lower-case path. */
		std::map<std::wstring, std::shared_ptr<MX_MODULE_INFO>>			m_mCache;
		/** The API set contracts by hashed (lower-case, version-truncated) name. */
		std::unordered_map<std::wstring, MX_APISET>						m_mApiSets;
		/** The schema file the contracts came from. */
		std::wstring													m_wsApiSetFile;
		/** The modification time of the schema file. */
		int64_t															m_i64ApiSetTime = -1;
		/** The schema version, or 0. */
		uint32_t														m_ui32ApiSetVersion = 0;

		/** The environment of the current analysis. */
		MX_ENVIRONMENT													m_eEnv;
		/** The directories searched, in order, with their sources. */
		std::vector<std::pair<uint32_t, std::wstring>>					m_vSearch;
		/** The Known DLLs (lower case). */
		std::unordered_set<std::string>									m_sKnownDlls;
		/** The system directory of the current analysis. */
		std::wstring													m_wsSystemDir;
		/** The required machine of the current analysis. */
		uint16_t														m_ui16Machine = 0;
		/** The result being built. */
		MX_RESULT *														m_prResult = nullptr;
		/** Node indices by identity key. */
		std::unordered_map<std::wstring, size_t>						m_mNodeKeys;
		/** Node indices by requested name (lower case). */
		std::unordered_map<std::string, size_t>							m_mResolved;
		/** The parsed information of each node (null if not a usable file). */
		std::vector<std::shared_ptr<MX_MODULE_INFO>>					m_vNodeInfo;
		/** Nodes whose imports have not been examined yet. */
		std::vector<size_t>												m_vQueue;
		/** True if delay-load imports are followed. */
		bool															m_bIncludeDelay = true;
		/** The cancellation flag of the current analysis. */
		const std::atomic<bool> *										m_pabCancel = nullptr;


		// == Functions.
		/**
		 * Parses a module, using the cache when the file is unchanged.
		 *
		 * \param _wsPath The file.
		 * \return Returns the information, or null if the file does not exist.
		 **/
		std::shared_ptr<MX_MODULE_INFO>									Load( const std::wstring &_wsPath );

		/**
		 * Reads the API set schema if it is not already cached.
		 *
		 * \param _wsFile The schema DLL.
		 **/
		void															LoadApiSetSchema( const std::wstring &_wsFile );

		/**
		 * Reads the Known DLLs list of this computer.
		 **/
		void															LoadKnownDlls();

		/**
		 * Builds the directory search order.
		 *
		 * \param _wsRoot The analyzed file.
		 **/
		void															BuildSearchOrder( const std::wstring &_wsRoot );

		/**
		 * Resolves a module name to a node, creating the node (and, for an API set, its host) if needed.
		 *
		 * \param _sName The requested name.
		 * \param _sRequester The requesting node (used for importer-specific API set hosts).
		 * \return Returns the index of the node, or SIZE_MAX if the analysis is full.
		 **/
		size_t															Resolve( const std::string &_sName, size_t _sRequester );

		/**
		 * Adds a node.
		 *
		 * \param _wsKey The identity key.
		 * \param _nNode The node.
		 * \param _pmiInfo The parsed module, or null.
		 * \return Returns the index of the node, or SIZE_MAX if the analysis is full.
		 **/
		size_t															AddNode( const std::wstring &_wsKey, const MX_NODE &_nNode, const std::shared_ptr<MX_MODULE_INFO> &_pmiInfo );

		/**
		 * Gets or adds an edge.
		 *
		 * \param _sFrom The requesting node.
		 * \param _sTo The required node.
		 * \param _ui32Relation The relationship (MX_RELATION).
		 * \param _sName The name as written by the requester.
		 * \return Returns the index of the edge, or SIZE_MAX if the analysis is full.
		 **/
		size_t															GetEdge( size_t _sFrom, size_t _sTo, uint32_t _ui32Relation, const std::string &_sName );

		/**
		 * Checks a symbol against a node, following API set hosts and forwarders.
		 *
		 * \param _sNode The node that should export the symbol.
		 * \param _sSymbol The symbol to check (its result fields are filled).
		 * \param _ui32Depth The forwarding depth.
		 * \param _vChain The forwarders already followed (for cycle detection).
		 **/
		void															CheckSymbol( size_t _sNode, MX_SYMBOL &_sSymbol, uint32_t _ui32Depth, std::vector<std::string> &_vChain );

		/**
		 * Adds a checked symbol to an edge unless the edge already lists it.
		 *
		 * \param _sEdge The edge, or SIZE_MAX.
		 * \param _sSymbol The symbol.
		 **/
		void															AddEdgeSymbol( size_t _sEdge, const MX_SYMBOL &_sSymbol );

		/**
		 * Gets the usable parsed module of a node.
		 *
		 * \param _sNode The node.
		 * \return Returns the information, or null if the node is not a usable file.
		 **/
		const MX_MODULE_INFO *											UsableInfo( size_t _sNode ) const;

		/**
		 * Gets the modification time and size of a file.
		 *
		 * \param _wsPath The file.
		 * \param _i64Time Receives the modification time.
		 * \param _ui64Size Receives the size.
		 * \return Returns true if the file exists.
		 **/
		static bool														FileStamp( const std::wstring &_wsPath, int64_t &_i64Time, uint64_t &_ui64Size );

		/**
		 * Converts a string to lower case (ASCII only).
		 *
		 * \param _sText The text.
		 * \return Returns the lower-case text.
		 **/
		static std::string												Lower( std::string _sText );

		/**
		 * Converts a wide string to lower case.
		 *
		 * \param _wsText The text.
		 * \return Returns the lower-case text.
		 **/
		static std::wstring												LowerW( std::wstring _wsText );

		/**
		 * Joins a directory and a file name.
		 *
		 * \param _wsDir The directory.
		 * \param _wsFile The file name.
		 * \return Returns the path.
		 **/
		static std::wstring												Join( const std::wstring &_wsDir, const std::wstring &_wsFile );

		/**
		 * Converts an ASCII string to a wide string.
		 *
		 * \param _sText The text.
		 * \return Returns the wide text.
		 **/
		static std::wstring												Widen( const std::string &_sText );

		/**
		 * Determines whether the analysis should stop.
		 *
		 * \return Returns true if cancellation was requested.
		 **/
		bool															Cancelled() const { return m_pabCancel && m_pabCancel->load(); }
	};

}	// namespace mx
