#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeDebugInfo.h"
#include "MXPeObject.h"
#include "../Symbols/MXSymbolManager.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeDebugDiagram
	 * \brief Draws the layout of a CodeView record, or labeled byte regions (the 28-byte record and its payload).
	 **/
	class CPeDebugDiagram : public CPeControl {
	public :
		CPeDebugDiagram( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** What is drawn. */
		enum MX_MODE : uint32_t {
			MX_M_LAYOUT,												/**< The fixed layout of a record (boxes). */
			MX_M_BYTES,													/**< Byte regions. */
		};


		// == Types.
		/** A box of a record layout. */
		struct MX_BOX {
			CSecureWString												swsTitle;									/**< The field. */
			CSecureWString												swsSize;									/**< Its size. */
			CSecureWString												swsValue;									/**< An example value, or empty. */
			uint32_t													ui32Kind = CPeDebugInfo::MX_SK_UNKNOWN;		/**< The kind (CPeDebugInfo::MX_SEGMENT_KIND). */
			uint32_t													ui32Weight = 1;								/**< The relative width. */
		};

		/** A region of bytes. */
		struct MX_REGION {
			CSecureWString												swsTitle;									/**< The title. */
			CSecureWString												swsNote;									/**< Text after the title. */
			uint64_t													ui64Base = 0;								/**< The offset shown for the first byte. */
			std::vector<uint8_t>										vBytes;										/**< The bytes. */
			std::vector<CPeDebugInfo::MX_SEGMENT>						vSegments;									/**< Labeled ranges (relative to the first byte). */
			uint64_t													ui64Hidden = 0;								/**< Bytes not shown because of the display limit. */
		};

		/** The data to draw. */
		struct MX_DATA {
			bool														bValid = false;								/**< True if there is something to draw. */
			CSecureWString												swsMessage;									/**< Shown instead of the content. */
			CSecureWString												swsTitle;									/**< The title of a layout. */
			CSecureWString												swsNote;									/**< The note under a layout. */
			std::vector<MX_BOX>											vBoxes;										/**< The boxes (MX_M_LAYOUT). */
			std::vector<MX_REGION>										vRegions;									/**< The regions (MX_M_BYTES). */
		};


		// == Functions.
		/**
		 * Sets what is drawn.
		 *
		 * \param _ui32Mode The mode (MX_MODE).
		 * \param _dData The data.
		 **/
		void															SetData( uint32_t _ui32Mode, const MX_DATA &_dData );

		/**
		 * Gets the height needed to draw everything.
		 *
		 * \param _iWidth The width.
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight( int _iWidth ) const { return Render( NULL, _iWidth ); }

		/**
		 * Gets the color of a kind of segment.
		 *
		 * \param _ui32Kind The kind (CPeDebugInfo::MX_SEGMENT_KIND).
		 * \return Returns the color.
		 **/
		static COLORREF													KindColor( uint32_t _ui32Kind );


	protected :
		// == Members.
		/** The mode. */
		uint32_t														m_ui32Mode = MX_M_LAYOUT;
		/** The data. */
		MX_DATA															m_dData;


		// == Functions.
		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override { Render( _hDc, int( _rClient.Width() ) ); }

		/**
		 * Lays out and optionally draws the content.
		 *
		 * \param _hDc The device context, or NULL to measure only.
		 * \param _iWidth The width.
		 * \return Returns the height of the content.
		 **/
		int																Render( HDC _hDc, int _iWidth ) const;
	};

	/**
	 * Class CPeDebugPage
	 * \brief The Debug Information page: debug-directory records, decoded payloads, symbol files, the symbol browser, and raw bytes.
	 **/
	class CPeDebugPage : public CPeControl {
	public :
		CPeDebugPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeDebugPage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Select an item on the PE Structure page (the value is its lParam). */
			MX_A_RECORD_IN_HEX,											/**< Select a 28-byte record in Deus Hex Machina. */
			MX_A_DATA_IN_HEX,											/**< Select a payload in Deus Hex Machina. */
			MX_A_RANGE_IN_HEX,											/**< Select an image range in Deus Hex Machina. */
			MX_A_DISASSEMBLE,											/**< Show code in the disassembler. */
			MX_A_GO_TO_SECTION,											/**< Show a section on the Sections page (the value is the section index). */
		};

		/** Location filters. */
		enum MX_LOCATION_FILTER : uint32_t {
			MX_LF_ALL,
			MX_LF_MAPPED,
			MX_LF_FILE_ONLY,
			MX_LF_NONE,
		};

		/** Address modes. */
		enum MX_ADDRESS_MODES : uint32_t {
			MX_AM_RVA,
			MX_AM_PREFERRED_VA,
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,
			MX_IT_DECODED,
			MX_IT_FILES,
			MX_IT_BROWSER,
			MX_IT_RAW,
			MX_IT_VALIDATION,
		};

		/** Raw-byte scopes. */
		enum MX_RAW_SCOPE : uint32_t {
			MX_RS_BOTH,
			MX_RS_HEADER,
			MX_RS_PAYLOAD,
		};

		/** Export formats. */
		enum MX_EXPORT_FORMAT : uint32_t {
			MX_EF_CSV,
			MX_EF_TSV,
			MX_EF_JSON,
			MX_EF_TEXT,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_DIRECTORY_IN_HEX										= 800,
			MX_CI_FILTER,
			MX_CI_TYPE,
			MX_CI_LOCATION,
			MX_CI_ADDRESSES,
			MX_CI_LIST,
			MX_CI_RECORD_IN_HEX,
			MX_CI_DATA_IN_HEX,
			MX_CI_EXTRACT,
			MX_CI_TABS,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_LOCATE,
			MX_CI_DECODED_TABLE,
			MX_CI_RANGE_IN_HEX,
			MX_CI_DISASSEMBLE_RANGE,
			MX_CI_DIAGRAM,
			MX_CI_SOURCE,
			MX_CI_FIND_SYMBOLS,
			MX_CI_LOAD_SELECTED,
			MX_CI_UNLOAD,
			MX_CI_ADD_FILE,
			MX_CI_CANDIDATES,
			MX_CI_SYMBOL_FILTER,
			MX_CI_KIND,
			MX_CI_SYMBOLS,
			MX_CI_SYMBOL_IN_HEX,
			MX_CI_DISASSEMBLE_SYMBOL,
			MX_CI_SCOPE,
			MX_CI_CHECKS,
		};

		/** The ID of the search timer. */
		static constexpr UINT_PTR										MX_SEARCH_TIMER = 0x5DB6;


		// == Functions.
		/**
		 * Fills the page from a PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was filled.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Gets the debug information (for other parts of MHS X).
		 *
		 * \return Returns the parsed debug directory.
		 **/
		const CPeDebugInfo &											DebugInfo() const { return m_diDebug; }

		/**
		 * Called when symbols are loaded or released for any image.
		 *
		 * \param _wsImagePath The image.
		 **/
		void															SymbolsChanged( const std::wstring &_wsImagePath );

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selected record.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary and the shown records.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, file offset or value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The debug directory. */
		CPeDebugInfo													m_diDebug;
		/** The selected record. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** The records shown. */
		std::vector<size_t>												m_vShown;
		/** The lowercase filter. */
		CSecureWString													m_swsFilter;
		/** The types offered by the Type drop-down (after All types). */
		std::vector<uint32_t>											m_vTypeChoices;
		/** The type filter (0xFFFFFFFF for all types). */
		uint32_t														m_ui32TypeFilter = 0xFFFFFFFF;
		/** The location filter (MX_LOCATION_FILTER). */
		uint32_t														m_ui32Location = MX_LF_ALL;
		/** The address mode (MX_ADDRESS_MODES). */
		uint32_t														m_ui32AddressMode = MX_AM_RVA;
		/** The address mode the columns were built for. */
		uint32_t														m_ui32ColumnsMode = 0xFFFFFFFF;
		/** The raw-byte scope (MX_RAW_SCOPE). */
		uint32_t														m_ui32RawScope = MX_RS_BOTH;
		/** The selected row of the decoded table. */
		size_t															m_sSelRow = SIZE_MAX;
		/** The search sources (CSymbolManager::MX_SEARCH_SOURCES). */
		uint32_t														m_ui32Sources = CSymbolManager::MX_SS_LOCAL;
		/** The running search, if any. */
		std::shared_ptr<CSymbolManager::MX_SEARCH_STATE>				m_pssSearch;
		/** True to load the first matching candidate when the search ends. */
		bool															m_bAutoLoad = false;
		/** The candidates. */
		std::vector<CSymbolManager::MX_CANDIDATE>						m_vCandidates;
		/** The search log. */
		std::vector<std::wstring>										m_vLog;
		/** The selected candidate. */
		size_t															m_sSelCandidate = SIZE_MAX;
		/** The result of the last symbol action. */
		CSecureWString													m_swsSymbolMessage;
		/** True if the last symbol action failed. */
		bool															m_bSymbolError = false;
		/** The loaded symbols of this image. */
		std::shared_ptr<const CSymbolManager::MX_SYMBOL_SET>			m_pssSymbols;
		/** The symbols shown in the browser. */
		std::vector<size_t>												m_vShownSymbols;
		/** Sizes inferred from the exception table (by symbol index; 0 if none). */
		std::vector<uint32_t>											m_vInferredSizes;
		/** The selected symbol. */
		size_t															m_sSelSymbol = SIZE_MAX;
		/** The lowercase symbol filter. */
		CSecureWString													m_swsSymbolFilter;
		/** The symbol kind filter (0 for all, otherwise CPdbFile::MX_SYMBOL_KIND + 1). */
		uint32_t														m_ui32Kind = 0;
		/** The result of the last export or extraction. */
		CSecureWString													m_swsMessage;
		/** True if the last export or extraction failed. */
		bool															m_bMessageError = false;
		/** The summary segments (label, value). */
		std::vector<std::pair<CSecureWString, CSecureWString>>			m_vSummary;

		/** The Directory in Hex button. */
		CWidget *														m_pwDirectoryInHex = nullptr;
		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The type drop-down. */
		CWidget *														m_pwType = nullptr;
		/** The location drop-down. */
		CWidget *														m_pwLocation = nullptr;
		/** The address drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The record list. */
		CPeTable *														m_ptList = nullptr;
		/** Record in Hex, Data in Hex, and Extract Data. */
		CWidget *														m_pwButtons[3] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The left property grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The right property grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** The Locate Symbol File button. */
		CWidget *														m_pwLocate = nullptr;
		/** The decoded table. */
		CPeTable *														m_ptDecoded = nullptr;
		/** Range in Hex and Disassemble Range. */
		CWidget *														m_pwRangeButtons[2] = {};
		/** The diagram. */
		CPeDebugDiagram *												m_pddDiagram = nullptr;
		/** The source drop-down. */
		CWidget *														m_pwSource = nullptr;
		/** Find Symbols, Load Selected, Unload Symbols, and Add File. */
		CWidget *														m_pwSymbolButtons[4] = {};
		/** The candidate list. */
		CPeTable *														m_ptCandidates = nullptr;
		/** The symbol filter. */
		CWidget *														m_pwSymbolFilter = nullptr;
		/** The kind drop-down. */
		CWidget *														m_pwKind = nullptr;
		/** The symbol list. */
		CPeTable *														m_ptSymbols = nullptr;
		/** Symbol in Hex and Disassemble Symbol. */
		CWidget *														m_pwBrowserButtons[2] = {};
		/** The raw-byte scope drop-down. */
		CWidget *														m_pwScope = nullptr;
		/** The validation table. */
		CPeTable *														m_ptChecks = nullptr;

		/** The message card (no directory). */
		LSW_RECT														m_rMessageCard = {};
		/** The toolbar card. */
		LSW_RECT														m_rToolbarCard = {};
		/** The list card. */
		LSW_RECT														m_rListCard = {};
		/** The inspector card. */
		LSW_RECT														m_rInspectorCard = {};
		/** The identity card on the Symbol Files tab. */
		LSW_RECT														m_rIdentityCard = {};
		/** The diagram card on the Decoded Data tab. */
		LSW_RECT														m_rDiagramCard = {};
		/** Label positions (Type, Location, Address). */
		POINT															m_ptLabels[3] = {};
		/** The top of the first card. */
		int																m_iCardsTop = 0;
		/** The top of the list footer. */
		int																m_iListFootY = 0;
		/** The top of the inspector header. */
		int																m_iInspectorHeadY = 0;
		/** The top of the content area of the inspector. */
		int																m_iContentTop = 0;
		/** The top of the titles above the decoded grids. */
		int																m_iGridTitleY = 0;
		/** The left edge of the right column on the Decoded Data tab. */
		int																m_iRightColX = 0;
		/** The top of the title above the decoded table. */
		int																m_iTableTitleY = 0;
		/** The top of the note under a table or diagram. */
		int																m_iNoteY = 0;
		/** The position of the label of the tab drop-down (source, kind, or scope). */
		POINT															m_ptTabLabel = {};
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;

		/** The function called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** The function called after the selection changes. */
		std::function<void ()>											m_fOnSelChanged;


		// == Functions.
		/**
		 * Creates the children.
		 *
		 * \return Returns true if every child was created.
		 **/
		bool															CreateChildren();

		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Applies the filters and fills the list.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the list from m_vShown.
		 **/
		void															FillList();

		/**
		 * Fills the inspector for the selected record.
		 **/
		void															UpdateInspector();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Fills the symbol browser.
		 **/
		void															FillSymbols();

		/**
		 * Fills the candidate list.
		 **/
		void															FillCandidates();

		/**
		 * Updates the symbol-file checks of the debug information.
		 **/
		void															UpdateSymbolChecks();

		/**
		 * Starts a symbol search.
		 *
		 * \param _ui32Sources The sources (CSymbolManager::MX_SEARCH_SOURCES).
		 * \param _bAutoLoad True to load the first match when the search ends.
		 **/
		void															FindSymbols( uint32_t _ui32Sources, bool _bAutoLoad );

		/**
		 * Collects the results of the running search.
		 *
		 * \param _bFinal True if the search has ended.
		 **/
		void															CollectSearch( bool _bFinal );

		/**
		 * Loads a candidate.
		 *
		 * \param _sCandidate The candidate.
		 **/
		void															LoadCandidate( size_t _sCandidate );

		/**
		 * Lets the user choose a symbol file to examine.
		 **/
		void															AddFile();

		/**
		 * Builds the expected identity from the CodeView record.
		 *
		 * \param _eExpected Receives the identity.
		 * \return Returns true if the image has a CodeView record.
		 **/
		bool															Expected( CSymbolManager::MX_EXPECTED &_eExpected ) const;

		/**
		 * Gets the embedded Portable PDB record, if any.
		 *
		 * \return Returns the entry, or nullptr.
		 **/
		const CPeDebugInfo::MX_ENTRY *									EmbeddedPdb() const;

		/**
		 * Shows the context menu of the list.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															ListMenu( INT _iX, INT _iY );

		/**
		 * Saves the payload of a record.
		 *
		 * \param _sEntry The record.
		 **/
		void															ExtractData( size_t _sEntry );

		/**
		 * Exports records to a file.
		 *
		 * \param _vEntries The records.
		 **/
		void															ExportEntries( const std::vector<size_t> &_vEntries );

		/**
		 * Writes bytes to a file chosen by the user.
		 *
		 * \param _wsDefault The suggested file name.
		 * \param _wsExtension The extension with its dot.
		 * \param _pui8Data The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if the file was written.
		 **/
		bool															SaveBytes( const std::wstring &_wsDefault, const std::wstring &_wsExtension, const uint8_t * _pui8Data, size_t _sSize );

		/**
		 * Determines whether a record passes the filters.
		 *
		 * \param _sEntry The record.
		 * \return Returns true if the record matches.
		 **/
		bool															Matches( size_t _sEntry ) const;

		/**
		 * Gets the cells of a record.
		 *
		 * \param _sEntry The record.
		 * \return Returns the cells in column order.
		 **/
		std::vector<CSecureWString>										EntryCells( size_t _sEntry ) const;

		/**
		 * Formats an RVA for the current address mode.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the address.
		 **/
		CSecureWString													AddressText( uint32_t _ui32Rva ) const;

		/**
		 * Gets the index text of a record.
		 *
		 * \param _sEntry The record.
		 * \return Returns the index (1-based, at least two digits).
		 **/
		CSecureWString													IndexText( size_t _sEntry ) const;

		/**
		 * Gets the display name of a symbol.
		 *
		 * \param _sName The raw name.
		 * \return Returns the demangled name, or the raw name.
		 **/
		static CSecureWString											DisplayName( const std::string &_sName );

		/**
		 * Gets the color of a status.
		 *
		 * \param _ui32Status The status (CPeDebugInfo::MX_STATUS).
		 * \return Returns the color.
		 **/
		COLORREF														StatusColor( uint32_t _ui32Status ) const;

		/**
		 * Gets the text of a status with its symbol.
		 *
		 * \param _ui32Status The status (CPeDebugInfo::MX_STATUS).
		 * \return Returns the text.
		 **/
		static CSecureWString											StatusLabel( uint32_t _ui32Status );

		/**
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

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
