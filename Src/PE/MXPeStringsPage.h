#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeRelocations.h"
#include "MXPeStrings.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace mx {

	/**
	 * Class CPeStringsPreview
	 * \brief Draws a string with visible control characters, its C literal, and its bytes with surrounding context.
	 **/
	class CPeStringsPreview : public CPeControl {
	public :
		CPeStringsPreview( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** The data to draw. */
		struct MX_DATA {
			bool														bValid = false;								/**< True if there is something to draw. */
			CSecureWString												swsMessage;									/**< Shown instead of the content. */
			std::wstring												wsText;										/**< The decoded text. */
			bool														bTextTruncated = false;						/**< True if only the start of the text is shown. */
			uint64_t													ui64Base = 0;								/**< The file offset of the first byte. */
			std::vector<uint8_t>										vBytes;										/**< The bytes, with context. */
			size_t														sStringStart = 0;							/**< The first byte of the string in vBytes. */
			size_t														sStringSize = 0;							/**< The number of string bytes in vBytes. */
			size_t														sTerminator = 0;							/**< The number of terminator bytes after the string. */
			uint8_t														ui8Encoding = CPeStrings::MX_E_ASCII;		/**< The encoding (CPeStrings::MX_ENCODING). */
		};


		// == Functions.
		/**
		 * Sets what is drawn.
		 *
		 * \param _dData The data.
		 **/
		void															SetData( const MX_DATA &_dData );

		/**
		 * Gets the height needed to draw everything.
		 *
		 * \param _iWidth The width.
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight( int _iWidth ) const;


	protected :
		// == Members.
		/** The data. */
		MX_DATA															m_dData;


		// == Functions.
		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override { Render( _hDc, int( _rClient.Width() ), true ); }

		/**
		 * Lays out and optionally draws the content.
		 *
		 * \param _hDc The device context (used for measuring when _bDraw is false).
		 * \param _iWidth The width.
		 * \param _bDraw True to draw.
		 * \return Returns the height of the content.
		 **/
		int																Render( HDC _hDc, int _iWidth, bool _bDraw ) const;

		/**
		 * Measures or draws wrapped text.
		 *
		 * \param _hDc The device context.
		 * \param _wsText The text.
		 * \param _rRect The rectangle (its height is ignored when measuring).
		 * \param _fFont The font.
		 * \param _crColor The color.
		 * \param _bDraw True to draw.
		 * \return Returns the height of the text.
		 **/
		int																Wrapped( HDC _hDc, const std::wstring &_wsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, bool _bDraw ) const;
	};

	/**
	 * Class CPeStringsPage
	 * \brief The Strings page: ASCII, UTF-8, and UTF-16 strings found in the file, classified, attributed to the structures that hold them, and searchable.
	 *	The scan runs on a worker thread the first time the page is shown.
	 **/
	class CPeStringsPage : public CPeControl {
	public :
		CPeStringsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeStringsPage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_GO_TO_SECTION,											/**< Show a section on the Sections page (the value is the section index). */
			MX_A_GO_TO_IMPORT,											/**< Show an imported function (the value is its index in CPeObject::ImportFunctions()). */
			MX_A_GO_TO_IMPORT_MODULE,									/**< Show an imported DLL (the value is its index in CPeObject::ImportModules()). */
			MX_A_GO_TO_EXPORT,											/**< Show an export (the value is its index in CPeObject::ExportEntries()). */
		};

		/** Address modes. */
		enum MX_ADDRESS_MODES : uint32_t {
			MX_AM_FILE_OFFSET,
			MX_AM_RVA,
			MX_AM_PREFERRED_VA,
		};

		/** Encoding filters. */
		enum MX_ENCODING_FILTER : uint32_t {
			MX_EF_ALL,
			MX_EF_ASCII,
			MX_EF_UTF8,
			MX_EF_UTF16,
		};

		/** Category filters (after these come the categories, offset by MX_CF_FIRST). */
		enum MX_CATEGORY_FILTER : uint32_t {
			MX_CF_ALL,
			MX_CF_INTERESTING,
			MX_CF_FIRST,
		};

		/** Source filters. */
		enum MX_SOURCE_FILTER : uint32_t {
			MX_SF_ALL,
			MX_SF_STRUCTURES,
			MX_SF_NAMES,
			MX_SF_UNATTRIBUTED,
		};

		/** Location filters (after these come the sections, offset by MX_LF_FIRST). */
		enum MX_LOCATION_FILTER : uint32_t {
			MX_LF_ALL,
			MX_LF_HEADERS,
			MX_LF_OVERLAY,
			MX_LF_UNMAPPED,
			MX_LF_FIRST,
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,
			MX_IT_PREVIEW,
			MX_IT_REFERENCES,
			MX_IT_STATISTICS,
		};

		/** Export formats. */
		enum MX_EXPORT_FORMAT : uint32_t {
			MX_XF_CSV,
			MX_XF_TSV,
			MX_XF_JSON,
			MX_XF_TEXT,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_SCAN_OPTIONS											= 800,
			MX_CI_FILTER,
			MX_CI_CASE,
			MX_CI_CATEGORY,
			MX_CI_ENCODING,
			MX_CI_LOCATION,
			MX_CI_SOURCE,
			MX_CI_MIN_LENGTH,
			MX_CI_HIDE_NOISE,
			MX_CI_ADDRESSES,
			MX_CI_LIST,
			MX_CI_STRING_IN_HEX,
			MX_CI_FIND_REFERENCES,
			MX_CI_COPY_STRING,
			MX_CI_TABS,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_GO_TO_ORIGIN,
			MX_CI_PREVIEW,
			MX_CI_REFERENCES,
			MX_CI_REFERENCE_IN_HEX,
			MX_CI_STATISTICS,
		};

		/** The ID of the scan timer. */
		static constexpr UINT_PTR										MX_SCAN_TIMER = 0x5E71;
		/** The most rows shown in the list. */
		static constexpr size_t											MX_MAX_ROWS = 20000;


		// == Functions.
		/**
		 * Sets the PE file.  The scan starts the first time EnsureScanned() is called.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was prepared.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Starts the scan if it has not been started yet.
		 **/
		void															EnsureScanned();

		/**
		 * Gets the number of strings that pass the default filters (for the page badge).
		 *
		 * \return Returns the count, or SIZE_MAX if no scan has finished.
		 **/
		size_t															BadgeCount() const;

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the scan or the selected string.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary and the shown strings.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, file offset or index, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }

		/**
		 * Sets the function called when a scan finishes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnScanned( const std::function<void ()> &_fFunc ) { m_fOnScanned = _fFunc; }


	protected :
		// == Types.
		/** A background scan. */
		struct MX_JOB {
			std::atomic<bool>											abCancel { false };							/**< Set to stop the scan. */
			std::atomic<bool>											abDone { false };							/**< Set by the worker when it finishes. */
			std::atomic<uint64_t>										aui64Progress { 0 };						/**< The bytes scanned so far. */
			uint64_t													ui64Total = 0;								/**< The size of the file. */
			CPeStrings::MX_RESULT										rResult;									/**< The result. */
			bool														bOk = false;								/**< True if the scan succeeded. */
		};

		/** A row of the statistics table. */
		struct MX_STAT {
			uint32_t													ui32Group = 0;								/**< 0 = category, 1 = encoding, 2 = location, 3 = source. */
			uint32_t													ui32Value = 0;								/**< The filter value the row applies. */
			CSecureWString												swsName;									/**< The name. */
			size_t														sCount = 0;									/**< The number of strings. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The file of the PE file. */
		std::wstring													m_wsPath;
		/** The running or finished scan. */
		std::shared_ptr<MX_JOB>											m_spJob;
		/** The worker thread. */
		std::thread														m_tThread;
		/** The result of the last finished scan. */
		CPeStrings::MX_RESULT											m_rResult;
		/** True if m_rResult holds a scan. */
		bool															m_bHaveResult = false;
		/** True if the last scan failed. */
		bool															m_bFailed = false;
		/** True once a scan has been started. */
		bool															m_bStarted = false;
		/** True to start another scan when the running one stops. */
		bool															m_bRestart = false;
		/** The options of the next scan. */
		CPeStrings::MX_OPTIONS											m_oOptions;
		/** The base relocations (loaded on the first reference search). */
		CPeRelocations													m_rRelocs;
		/** True once m_rRelocs is loaded. */
		bool															m_bRelocsLoaded = false;
		/** The matching strings (indices into m_rResult.vStrings). */
		std::vector<uint32_t>											m_vFiltered;
		/** The selected string. */
		size_t															m_sSelString = SIZE_MAX;
		/** The filter text (lowercase unless m_bCase). */
		std::wstring													m_wsFilter;
		/** True for a case-sensitive filter. */
		bool															m_bCase = false;
		/** The category filter (MX_CATEGORY_FILTER, or MX_CF_FIRST + a category). */
		uint32_t														m_ui32Category = MX_CF_ALL;
		/** The encoding filter (MX_ENCODING_FILTER). */
		uint32_t														m_ui32Encoding = MX_EF_ALL;
		/** The location filter (MX_LOCATION_FILTER, or MX_LF_FIRST + a section). */
		uint32_t														m_ui32Location = MX_LF_ALL;
		/** The source filter (MX_SOURCE_FILTER). */
		uint32_t														m_ui32Source = MX_SF_ALL;
		/** The minimum length shown. */
		uint32_t														m_ui32MinLength = 5;
		/** True to hide likely noise. */
		bool															m_bHideNoise = true;
		/** The address mode (MX_ADDRESS_MODES). */
		uint32_t														m_ui32AddressMode = MX_AM_FILE_OFFSET;
		/** The address mode the columns were built for. */
		uint32_t														m_ui32ColumnsMode = 0xFFFFFFFF;
		/** The references of m_sRefString. */
		std::vector<CPeStrings::MX_REFERENCE>							m_vReferences;
		/** The string whose references are shown. */
		size_t															m_sRefString = SIZE_MAX;
		/** The selected reference. */
		size_t															m_sSelReference = SIZE_MAX;
		/** The statistics rows. */
		std::vector<MX_STAT>											m_vStats;
		/** The category counts used by the chips (strings that pass the length and noise filters). */
		size_t															m_sCategoryCounts[CPeStrings::MX_C_TOTAL] = {};
		/** The encoding counts of strings that pass the length and noise filters. */
		size_t															m_sEncodingCounts[CPeStrings::MX_E_TOTAL] = {};
		/** The number of strings that pass the length and noise filters. */
		size_t															m_sBaselineCount = 0;
		/** The number of likely-noise strings that pass the length filter. */
		size_t															m_sNoiseCount = 0;
		/** The number of interesting strings that pass the length and noise filters. */
		size_t															m_sInterestingCount = 0;
		/** The chips (rectangle in content coordinates, category filter value). */
		std::vector<std::pair<LSW_RECT, uint32_t>>						m_vChips;
		/** The result of the last export or copy. */
		CSecureWString													m_swsMessage;
		/** True if the last export failed. */
		bool															m_bMessageError = false;

		/** The Scan Options button. */
		CWidget *														m_pwScanOptions = nullptr;
		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The Match case check box. */
		CWidget *														m_pwCase = nullptr;
		/** The category drop-down. */
		CWidget *														m_pwCategory = nullptr;
		/** The encoding drop-down. */
		CWidget *														m_pwEncoding = nullptr;
		/** The location drop-down. */
		CWidget *														m_pwLocation = nullptr;
		/** The source drop-down. */
		CWidget *														m_pwSource = nullptr;
		/** The minimum-length drop-down. */
		CWidget *														m_pwMinLength = nullptr;
		/** The Hide likely noise check box. */
		CWidget *														m_pwHideNoise = nullptr;
		/** The address drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The string list. */
		CPeTable *														m_ptList = nullptr;
		/** String in Hex, Find References, and Copy String. */
		CWidget *														m_pwButtons[3] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The left property grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The right property grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** The Go to Origin button. */
		CWidget *														m_pwGoToOrigin = nullptr;
		/** The preview. */
		CPeStringsPreview *												m_pspPreview = nullptr;
		/** The reference list. */
		CPeTable *														m_ptReferences = nullptr;
		/** The Reference in Hex button. */
		CWidget *														m_pwReferenceInHex = nullptr;
		/** The statistics table. */
		CPeTable *														m_ptStatistics = nullptr;

		/** The message card (scanning, failed, or empty). */
		LSW_RECT														m_rMessageCard = {};
		/** The toolbar card. */
		LSW_RECT														m_rToolbarCard = {};
		/** The list card. */
		LSW_RECT														m_rListCard = {};
		/** The inspector card. */
		LSW_RECT														m_rInspectorCard = {};
		/** Label positions (Category, Encoding, Location, Source, Min length, Addresses). */
		POINT															m_ptLabels[6] = {};
		/** The top of the chip row. */
		int																m_iChipsY = 0;
		/** The top of the list footer. */
		int																m_iListFootY = 0;
		/** The top of the inspector header. */
		int																m_iInspectorHeadY = 0;
		/** The top of the content area of the inspector. */
		int																m_iContentTop = 0;
		/** The top of the note under a table. */
		int																m_iNoteY = 0;
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;

		/** The function called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** The function called after the selection changes. */
		std::function<void ()>											m_fOnSelChanged;
		/** The function called when a scan finishes. */
		std::function<void ()>											m_fOnScanned;


		// == Functions.
		/**
		 * Creates the children.
		 *
		 * \return Returns true if every child was created.
		 **/
		bool															CreateChildren();

		/**
		 * Starts a scan with m_oOptions (restarting a running one).
		 **/
		void															StartScan();

		/**
		 * Collects the result of a finished scan.
		 **/
		void															FinishScan();

		/**
		 * Fills the location drop-down from the sections.
		 **/
		void															FillLocations();

		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Applies the filters and fills the list.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the list from m_vFiltered.
		 **/
		void															FillList();

		/**
		 * Computes the statistics and the chip counts.
		 **/
		void															BuildStatistics();

		/**
		 * Fills the inspector for the selected tab.
		 **/
		void															UpdateInspector();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Finds references to the selected string.
		 **/
		void															FindReferences();

		/**
		 * Performs Go to Origin for a string.
		 *
		 * \param _sString The string.
		 * \return Returns true if the string has an origin to show.
		 **/
		bool															GoToOrigin( size_t _sString );

		/**
		 * Shows the Scan Options menu.
		 **/
		void															ScanOptionsMenu();

		/**
		 * Shows the context menu of the list.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															ListMenu( INT _iX, INT _iY );

		/**
		 * Exports strings to a file.
		 *
		 * \param _vStrings The strings.
		 **/
		void															ExportStrings( const std::vector<uint32_t> &_vStrings );

		/**
		 * Determines whether a string passes the filters.
		 *
		 * \param _sString The string.
		 * \return Returns true if the string matches.
		 **/
		bool															Matches( size_t _sString ) const;

		/**
		 * Determines whether a string passes the length and noise filters.
		 *
		 * \param _sString The string.
		 * \return Returns true if the string passes.
		 **/
		bool															PassesBaseline( const CPeStrings::MX_STRING &_sString ) const;

		/**
		 * Gets the full text of a string, reading the file if the stored text was truncated.
		 *
		 * \param _sString The string.
		 * \return Returns the text (at most 1 MiB of bytes are decoded).
		 **/
		std::wstring													FullText( size_t _sString ) const;

		/**
		 * Gets the RVA of a string.
		 *
		 * \param _sString The string.
		 * \param _ui32Rva Receives the RVA.
		 * \return Returns true if the string is mapped.
		 **/
		bool															StringRva( const CPeStrings::MX_STRING &_sString, uint32_t &_ui32Rva ) const;

		/**
		 * Formats the address of a string for the current address mode.
		 *
		 * \param _sString The string.
		 * \return Returns the address, or a dash.
		 **/
		CSecureWString													AddressText( const CPeStrings::MX_STRING &_sString ) const;

		/**
		 * Formats an RVA for the current address mode.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the address.
		 **/
		CSecureWString													RvaText( uint32_t _ui32Rva ) const;

		/**
		 * Gets the name of a location.
		 *
		 * \param _ui16Location The location (section index or CPeStrings::MX_LOCATION).
		 * \return Returns the name.
		 **/
		CSecureWString													LocationName( uint16_t _ui16Location ) const;

		/**
		 * Describes the origin of a string (for example the DLL of an imported function).
		 *
		 * \param _sString The string.
		 * \return Returns the description.
		 **/
		CSecureWString													OriginText( const CPeStrings::MX_STRING &_sString ) const;

		/**
		 * Gets the text shown in the String column (single line, control characters made visible).
		 *
		 * \param _wsText The text.
		 * \param _bTruncated True to append an ellipsis.
		 * \return Returns the text.
		 **/
		static CSecureWString											DisplayText( const std::wstring &_wsText, bool _bTruncated );

		/**
		 * Gets the width of the content.
		 *
		 * \return Returns the width in pixels.
		 **/
		int																ContentWidth() const;

		/**
		 * Measures and optionally draws the summary lines under the title.
		 *
		 * \param _hDc The device context.
		 * \param _bDraw True to draw.
		 * \return Returns the bottom of the summary in content coordinates.
		 **/
		int																SummaryBottom( HDC _hDc, bool _bDraw ) const;

		/**
		 * Gets the width of a button that shows its text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called after the page scrolls.
		 **/
		virtual void													Scrolled() override { Layout(); }

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * WM_COMMAND from a child.
		 **/
		virtual LSW_HANDLED												Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * WM_TIMER.
		 **/
		virtual LSW_HANDLED												Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_KEYDOWN.
		 **/
		virtual LSW_HANDLED												KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
