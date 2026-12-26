#pragma once

#include "MXPeDependencies.h"
#include "MXPeObject.h"
#include "MXPeSignatures.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeValidation
	 * \brief Validates a PE file: headers, sections, imports, exports, dependencies, resources, relocations, the exception table, TLS,
	 *	the load configuration, debug information, signatures, entropy, the physical layout, .NET metadata, and the Rich header.  Every
	 *	rule produces at least one result (a finding, Passed, Not evaluated, or Not applicable), and rules that depend on a damaged
	 *	structure report which prerequisite rule prevented their evaluation.  The file is only read; it is never loaded or run.
	 **/
	class CPeValidation {
	public :
		// == Enumerations.
		/** Result statuses, most severe first. */
		enum MX_STATUS : uint8_t {
			MX_S_ERROR,													/**< A malformed structure, invalid range, or other significant failure. */
			MX_S_WARNING,												/**< A compatibility problem, specification deviation, or hardening concern. */
			MX_S_INFO,													/**< A noteworthy characteristic. */
			MX_S_NOT_EVALUATED,											/**< The check could not be performed or was not requested. */
			MX_S_NOT_APPLICABLE,										/**< The check does not apply to this file. */
			MX_S_PASSED,												/**< The check completed successfully. */
			MX_S_TOTAL,
		};

		/** Categories. */
		enum MX_CATEGORY : uint8_t {
			MX_C_HEADERS,
			MX_C_SECTIONS,
			MX_C_IMPORTS,
			MX_C_EXPORTS,
			MX_C_DEPENDENCIES,
			MX_C_RESOURCES,
			MX_C_RELOCATIONS,
			MX_C_EXCEPTIONS,
			MX_C_TLS,
			MX_C_LOAD_CONFIG,
			MX_C_DEBUG,
			MX_C_SIGNATURES,
			MX_C_ENTROPY,
			MX_C_LAYOUT,
			MX_C_DOTNET,
			MX_C_RICH,
			MX_C_TOTAL,
		};

		/** Validation profiles. */
		enum MX_PROFILE : uint8_t {
			MX_P_STRUCTURAL,											/**< Structure, bounds, mapping, and consistency. */
			MX_P_RECOMMENDED,											/**< Plus compatibility checks and useful advisories. */
			MX_P_STRICT,												/**< Plus unusual layouts, noncanonical structures, and padding. */
		};

		/** The PE Works pages a result can refer to. */
		enum MX_PAGE : uint8_t {
			MX_PG_NONE,
			MX_PG_OVERVIEW,
			MX_PG_STRUCTURE,
			MX_PG_SECTIONS,
			MX_PG_DATA_DIRECTORIES,
			MX_PG_IMPORTS,
			MX_PG_EXPORTS,
			MX_PG_DEPENDENCIES,
			MX_PG_RESOURCES,
			MX_PG_RELOCATIONS,
			MX_PG_EXCEPTIONS,
			MX_PG_TLS,
			MX_PG_LOAD_CONFIG,
			MX_PG_DEBUG,
			MX_PG_SIGNATURES,
			MX_PG_ENTROPY,
			MX_PG_DOTNET,
			MX_PG_RICH,
		};

		/** Report formats. */
		enum MX_FORMAT : uint32_t {
			MX_F_TEXT,
			MX_F_CSV,
			MX_F_JSON,
		};


		// == Types.
		/** A result. */
		struct MX_RESULT {
			uint32_t													ui32Rule = 0;								/**< The rule key (category << 16 | number). */
			uint8_t														ui8Status = MX_S_PASSED;					/**< The status (MX_STATUS). */
			std::wstring												wsFinding;									/**< A concise description. */
			std::wstring												wsField;									/**< The structure, member, or region involved. */
			bool														bOffset = false;							/**< True if ui64Offset is set. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the field or data. */
			uint64_t													ui64Length = 0;								/**< The number of bytes of the field or region. */
			bool														bRva = false;								/**< True if ui32Rva is set. */
			uint32_t													ui32Rva = 0;								/**< An address the field refers to. */
			std::wstring												wsObserved;									/**< What was found. */
			std::wstring												wsExpected;									/**< What is required or recommended. */
			std::wstring												wsExplanation;								/**< Why the result was produced. */
			std::wstring												wsAction;									/**< What to do about it. */
			uint8_t														ui8Page = MX_PG_NONE;						/**< The related page (MX_PAGE). */
			uint64_t													ui64Target = UINT64_MAX;					/**< An item on that page (for example a section index), or UINT64_MAX. */
			uint32_t													ui32Prereq = 0;								/**< The rule that prevented evaluation, or 0. */
		};

		/** A rule that ran (or was skipped). */
		struct MX_RULE_INFO {
			uint32_t													ui32Rule = 0;								/**< The rule key. */
			std::wstring												wsTitle;									/**< The name of the check. */
			uint8_t														ui8Profile = MX_P_STRUCTURAL;				/**< The least profile that runs it. */
			uint8_t														ui8Worst = MX_S_PASSED;						/**< The most severe status it produced. */
		};

		/** Options of a run. */
		struct MX_OPTIONS {
			uint8_t														ui8Profile = MX_P_RECOMMENDED;				/**< The profile (MX_PROFILE). */
			std::function<bool ( const std::atomic<bool> &, CPeDependencies::MX_RESULT & )>
																		fDependencies;								/**< Runs the dependency analysis, or empty to skip it. */
			CPeSignatures::MX_TRUST_HOOK								thTrust;									/**< The trust hook for signature verification, or empty. */
			CPeSignatures::MX_SETTINGS									sSignatureSettings;							/**< Signature verification settings. */
		};

		/** The result of a run. */
		struct MX_REPORT {
			bool														bComplete = false;							/**< True if every stage ran. */
			bool														bCancelled = false;							/**< True if the run was cancelled. */
			uint8_t														ui8Profile = MX_P_RECOMMENDED;				/**< The profile used. */
			std::wstring												wsFile;										/**< The file. */
			uint64_t													ui64FileSize = 0;							/**< The size of the file. */
			int64_t														i64Time = 0;								/**< When the run finished (seconds since 1970). */
			std::vector<MX_RULE_INFO>									vRules;										/**< The rules. */
			std::vector<MX_RESULT>										vResults;									/**< The results. */
			size_t														sCounts[MX_S_TOTAL] = {};					/**< The number of results of each status. */
		};


		// == Functions.
		/**
		 * Validates a file.
		 *
		 * \param _poPe The file.
		 * \param _oOptions The options.
		 * \param _abCancel Set to true (from any thread) to stop.
		 * \param _aui32Progress Receives the progress (0 to 1000).
		 * \param _rReport Receives the report.
		 * \return Returns true if the run finished.
		 **/
		static bool														Run( const CPeObject &_poPe, const MX_OPTIONS &_oOptions, const std::atomic<bool> &_abCancel,
			std::atomic<uint32_t> &_aui32Progress, MX_REPORT &_rReport );

		/**
		 * Gets the identifier of a rule (for example "SEC-004").
		 *
		 * \param _ui32Rule The rule key.
		 * \return Returns the identifier.
		 **/
		static std::wstring												RuleId( uint32_t _ui32Rule );

		/**
		 * Gets the name of a category.
		 *
		 * \param _ui8Category The category (MX_CATEGORY).
		 * \return Returns the name.
		 **/
		static std::wstring												CategoryName( uint8_t _ui8Category );

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui8Status The status (MX_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												StatusName( uint8_t _ui8Status );

		/**
		 * Gets the name of a profile.
		 *
		 * \param _ui8Profile The profile (MX_PROFILE).
		 * \return Returns the name.
		 **/
		static std::wstring												ProfileName( uint8_t _ui8Profile );

		/**
		 * Gets the name of a page.
		 *
		 * \param _ui8Page The page (MX_PAGE).
		 * \return Returns the name, or an empty string.
		 **/
		static std::wstring												PageName( uint8_t _ui8Page );

		/**
		 * Gets the category of a rule.
		 *
		 * \param _ui32Rule The rule key.
		 * \return Returns the category.
		 **/
		static uint8_t													RuleCategory( uint32_t _ui32Rule ) { return uint8_t( _ui32Rule >> 16 ); }

		/**
		 * Makes a rule key.
		 *
		 * \param _ui8Category The category.
		 * \param _ui16Number The number within the category.
		 * \return Returns the key.
		 **/
		static uint32_t													Key( uint8_t _ui8Category, uint16_t _ui16Number ) { return (uint32_t( _ui8Category ) << 16) | _ui16Number; }

		/**
		 * Finds the title of a rule in a report.
		 *
		 * \param _rReport The report.
		 * \param _ui32Rule The rule key.
		 * \return Returns the title, or an empty string.
		 **/
		static std::wstring												RuleTitle( const MX_REPORT &_rReport, uint32_t _ui32Rule );

		/**
		 * Builds a report.
		 *
		 * \param _rReport The report.
		 * \param _vResults The indices of the results to include.
		 * \param _ui32Format The format (MX_FORMAT).
		 * \return Returns the text.
		 **/
		static std::wstring												ReportText( const MX_REPORT &_rReport, const std::vector<size_t> &_vResults, uint32_t _ui32Format );

		/**
		 * Formats a number in hexadecimal with a 0x prefix.
		 *
		 * \param _ui64Value The number.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text.
		 **/
		static std::wstring												Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Formats a number in decimal with digit grouping.
		 *
		 * \param _ui64Value The number.
		 * \return Returns the text.
		 **/
		static std::wstring												Dec( uint64_t _ui64Value );


	protected :
		// == Types.
		/** A mapped range of the file. */
		struct MX_SPAN {
			uint64_t													ui64Start = 0;								/**< The first byte. */
			uint64_t													ui64End = 0;								/**< The byte after the last. */
			std::wstring												wsName;										/**< What it is. */
			size_t														sSection = SIZE_MAX;						/**< The section, or SIZE_MAX. */
		};


		// == Members.
		/** The file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** The options. */
		const MX_OPTIONS *												m_poOptions = nullptr;
		/** Set to stop. */
		const std::atomic<bool> *										m_pabCancel = nullptr;
		/** The report being built. */
		MX_REPORT *														m_prReport = nullptr;
		/** The rule being evaluated. */
		size_t															m_sRule = SIZE_MAX;
		/** The number of results of the rule being evaluated. */
		size_t															m_sRuleResults = 0;
		/** The first result of the rule being evaluated. */
		size_t															m_sRuleFirst = 0;
		/** For each section, true if its raw data extends beyond the end of the file. */
		std::vector<bool>												m_vSectionTruncated;
		/** For each data directory, the rule that found it unusable, or 0. */
		std::vector<uint32_t>											m_vDirBlocked;
		/** For each data directory, why it is unusable. */
		std::vector<std::wstring>										m_vDirWhy;
		/** True if the section table is complete. */
		bool															m_bSectionTable = true;


		// == Functions.
		/**
		 * Starts a rule.
		 *
		 * \param _ui8Category The category.
		 * \param _ui16Number The number.
		 * \param _ui8Profile The least profile that runs the rule.
		 * \param _wsTitle The name of the check.
		 * \return Returns true if the rule should be evaluated; otherwise a Not evaluated result was added.
		 **/
		bool															Begin( uint8_t _ui8Category, uint16_t _ui16Number, uint8_t _ui8Profile, const std::wstring &_wsTitle );

		/**
		 * Adds a result to the current rule.
		 *
		 * \param _ui8Status The status.
		 * \param _wsFinding The finding.
		 * \param _ui8Page The related page.
		 * \return Returns the result, valid until the next result is added.
		 **/
		MX_RESULT &														Add( uint8_t _ui8Status, const std::wstring &_wsFinding, uint8_t _ui8Page );

		/**
		 * Finishes the current rule, adding a Passed result if it produced none.
		 *
		 * \param _wsPassed The text of the Passed result.
		 * \param _ui8Page The related page.
		 **/
		void															End( const std::wstring &_wsPassed, uint8_t _ui8Page );

		/**
		 * Finishes the current rule as Not applicable.
		 *
		 * \param _wsWhy Why the rule does not apply.
		 * \param _ui8Page The related page.
		 **/
		void															NotApplicable( const std::wstring &_wsWhy, uint8_t _ui8Page );

		/**
		 * Finishes the current rule as Not evaluated because of a prerequisite.
		 *
		 * \param _ui32Prereq The rule that prevented the evaluation (0 for none).
		 * \param _wsWhy Why the rule could not be evaluated.
		 * \param _ui8Page The related page.
		 **/
		void															NotEvaluated( uint32_t _ui32Prereq, const std::wstring &_wsWhy, uint8_t _ui8Page );

		/**
		 * Adds a whole rule from a check of another engine.
		 *
		 * \param _ui8Category The category.
		 * \param _ui16Number The number.
		 * \param _ui8Profile The least profile.
		 * \param _wsTitle The name of the check.
		 * \param _ui32Result The engine's result (0 pass, 1 info, 2 warning, 3 fail, 4 not applicable).
		 * \param _sCount The number of problems.
		 * \param _wsDetails The engine's description.
		 * \param _bOffset True if _ui64Offset is set.
		 * \param _ui64Offset The file offset of the structure.
		 * \param _ui64Length The size of the structure.
		 * \param _ui8Page The related page.
		 **/
		void															FromCheck( uint8_t _ui8Category, uint16_t _ui16Number, uint8_t _ui8Profile, const std::wstring &_wsTitle, uint32_t _ui32Result,
			size_t _sCount, const std::wstring &_wsDetails, bool _bOffset, uint64_t _ui64Offset, uint64_t _ui64Length, uint8_t _ui8Page );

		/**
		 * Adds every rule of a category as Not evaluated because of a prerequisite.
		 *
		 * \param _ui8Category The category.
		 * \param _vRules The numbers and titles of the rules.
		 * \param _ui32Prereq The prerequisite rule.
		 * \param _wsWhy Why the rules could not be evaluated.
		 * \param _ui8Page The related page.
		 **/
		void															BlockAll( uint8_t _ui8Category, const std::vector<std::pair<uint16_t, std::wstring>> &_vRules, uint32_t _ui32Prereq,
			const std::wstring &_wsWhy, uint8_t _ui8Page );

		/**
		 * Determines whether the run was cancelled.
		 *
		 * \return Returns true if the run should stop.
		 **/
		bool															Cancelled() const { return m_pabCancel && m_pabCancel->load(); }

		/**
		 * Gets the file offset of a field of the optional header.
		 *
		 * \param _ui32Pe32 The offset of the field in a PE32 optional header.
		 * \param _ui32Pe64 The offset of the field in a PE32+ optional header.
		 * \return Returns the file offset.
		 **/
		uint64_t														OptOffset( uint32_t _ui32Pe32, uint32_t _ui32Pe64 ) const;

		/**
		 * Gets the file offset of a field of a section header.
		 *
		 * \param _sSection The section.
		 * \param _ui32Field The offset of the field in the header.
		 * \return Returns the file offset.
		 **/
		uint64_t														SectionField( size_t _sSection, uint32_t _ui32Field ) const;

		/**
		 * Gets the file offset of a data directory entry.
		 *
		 * \param _ui32Dir The directory.
		 * \return Returns the file offset.
		 **/
		uint64_t														DirField( uint32_t _ui32Dir ) const { return uint64_t( m_ppoPe->DataDirsOffset() ) + uint64_t( _ui32Dir ) * 8; }

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section.
		 * \return Returns the name, or a description such as "section 3".
		 **/
		std::wstring													SectionName( size_t _sSection ) const;

		/**
		 * Finds the section that contains an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the section, or SIZE_MAX.
		 **/
		size_t															SectionOfRva( uint64_t _ui64Rva ) const;

		/**
		 * Determines whether an RVA range lies within the image and within one section or the headers.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _ui64Size The size.
		 * \return Returns true if the range is mapped.
		 **/
		bool															RangeMapped( uint64_t _ui64Rva, uint64_t _ui64Size ) const;

		/**
		 * Determines whether an RVA range is backed by bytes of the file.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _ui64Size The size.
		 * \return Returns true if every byte has file data.
		 **/
		bool															RangeInFile( uint64_t _ui64Rva, uint64_t _ui64Size ) const;

		/**
		 * Determines whether a data directory can be used, recording why not.
		 *
		 * \param _ui32Dir The directory.
		 * \param _ui32Prereq Receives the rule that made it unusable.
		 * \param _wsWhy Receives why.
		 * \return Returns true if the directory is blocked.
		 **/
		bool															DirBlocked( uint32_t _ui32Dir, uint32_t &_ui32Prereq, std::wstring &_wsWhy ) const;

		/**
		 * Gets the file offset of a data directory's data.
		 *
		 * \param _ui32Dir The directory.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the directory maps to file data.
		 **/
		bool															DirOffset( uint32_t _ui32Dir, uint64_t &_ui64Offset ) const;

		/**
		 * Reads bytes at an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _pvDst Receives the bytes.
		 * \param _ui32Size The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool															ReadRva( uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) const;

		/**
		 * Checks the DOS, COFF, and optional headers and the data directories.
		 **/
		void															CheckHeaders();

		/**
		 * Checks the section table.
		 **/
		void															CheckSections();

		/**
		 * Checks the physical layout.
		 **/
		void															CheckLayout();

		/**
		 * Checks the import, delay-load import, and bound import directories.
		 **/
		void															CheckImports();

		/**
		 * Checks the export directory.
		 **/
		void															CheckExports();

		/**
		 * Checks the resolution of dependencies.
		 **/
		void															CheckDependencies();

		/**
		 * Checks the resource directory.
		 **/
		void															CheckResources();

		/**
		 * Checks the base relocations, the exception table, TLS, the load configuration, and debug information.
		 **/
		void															CheckDirectories();

		/**
		 * Checks the attribute certificate table and the signatures.
		 **/
		void															CheckSignatures();

		/**
		 * Checks entropy.
		 *
		 * \param _aui32Progress Receives the progress.
		 * \param _ui32From The progress at the start of the stage.
		 * \param _ui32To The progress at the end of the stage.
		 **/
		void															CheckEntropy( std::atomic<uint32_t> &_aui32Progress, uint32_t _ui32From, uint32_t _ui32To );

		/**
		 * Checks .NET metadata and the Rich header.
		 **/
		void															CheckMetadata();
	};

}	// namespace mx
