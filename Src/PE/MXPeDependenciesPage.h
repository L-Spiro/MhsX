#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeDependencies.h"
#include "MXPeObject.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

namespace mx {

	/**
	 * The Dependencies page: a static, recursive view of the modules the file needs in a modeled target environment, as a
	 *	dependency tree or a list of unique modules, with an inspector that explains how each module was resolved, which symbols
	 *	it must provide, and who requires it.  The analysis runs on a worker thread and never loads or runs any module.
	 **/
	class CPeDependenciesPage : public CPeControl {
	public :
		CPeDependenciesPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeDependenciesPage();


		// == Enumerations.
		/** The actions offered for the selected module. */
		enum MX_ACTIONS : uint32_t {
			MX_A_OPEN_MODULE,											/**< Open the module in a new PE Works tab. */
			MX_A_GO_TO_IMPORTS,											/**< Show the import descriptor on the Imports page. */
			MX_A_LOCATE_FILE,											/**< Show the file in Explorer. */
		};

		/** The views. */
		enum MX_VIEW : uint32_t {
			MX_V_TREE,													/**< The dependency tree. */
			MX_V_UNIQUE,												/**< One row per unique module. */
		};

		/** The Status filter. */
		enum MX_STATUS_FILTER : uint32_t {
			MX_SF_ALL,													/**< Every row. */
			MX_SF_PROBLEMS,												/**< Rows with any problem. */
			MX_SF_RESOLVED,												/**< Resolved rows. */
			MX_SF_MISSING_MODULE,										/**< Missing modules. */
			MX_SF_WRONG_MACHINE,										/**< Architecture mismatches. */
			MX_SF_MISSING_SYMBOLS,										/**< Missing symbols. */
			MX_SF_APISET,												/**< API set contracts. */
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,												/**< Module Details. */
			MX_IT_TRACE,												/**< Resolution Trace. */
			MX_IT_SYMBOLS,												/**< Required Symbols. */
			MX_IT_REQUIRED_BY,											/**< Required By. */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_PROFILE												= 400,
			MX_CI_ENVIRONMENT,
			MX_CI_REANALYZE,
			MX_CI_VIEW,
			MX_CI_STATUS,
			MX_CI_FILTER,
			MX_CI_DELAY,
			MX_CI_EXPAND_ALL,
			MX_CI_COLLAPSE_ALL,
			MX_CI_TABLE,
			MX_CI_OPEN_MODULE,
			MX_CI_GO_TO_IMPORTS,
			MX_CI_LOCATE_FILE,
			MX_CI_TABS,
			MX_CI_PROPERTIES,
			MX_CI_DETAIL_TABLE,
			MX_CI_ENV_MACHINE,
			MX_CI_ENV_CONTEXT,
			MX_CI_ENV_APP_DIR,
			MX_CI_ENV_SYSTEM_DIR,
			MX_CI_ENV_EXTRA_DIRS,
			MX_CI_ENV_KNOWN_DLLS,
			MX_CI_ENV_APISET,
			MX_CI_ENV_CANCEL,
			MX_CI_ENV_APPLY,
		};


		// == Functions.
		/**
		 * Sets the PE file.  The analysis starts the first time EnsureAnalyzed() is called.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was prepared.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Starts the analysis if it has not been started yet.
		 **/
		void															EnsureAnalyzed();

		/**
		 * Gets the number of unique dependencies found by the last analysis.
		 *
		 * \return Returns the number of modules other than the analyzed file, or SIZE_MAX if no analysis has finished.
		 **/
		size_t															UniqueCount() const;

		/**
		 * Gets the text for the status bar (the environment and the status of the selected module).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Builds the page as text (the summary, the rows shown, and the inspector).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui32Status The status (CPeDependencies::MX_STATUS).
		 * \return Returns the name.
		 **/
		static CSecureWString											StatusName( uint32_t _ui32Status );

		/**
		 * Gets the name of a relationship.
		 *
		 * \param _ui32Relation The relationship (CPeDependencies::MX_RELATION).
		 * \return Returns the name.
		 **/
		static CSecureWString											RelationName( uint32_t _ui32Relation );

		/**
		 * Sets the function called when an action button is clicked.
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS), the file of the module, and the index of the import descriptor (for MX_A_GO_TO_IMPORTS).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, const std::wstring &, uint32_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called when the selection or the status text changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }

		/**
		 * Sets the function called when an analysis finishes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnAnalyzed( const std::function<void ()> &_fFunc ) { m_fOnAnalyzed = _fFunc; }


	protected :
		// == Types.
		/** A background analysis. */
		struct MX_JOB {
			std::atomic<bool>											abCancel { false };							/**< Set to stop the analysis. */
			std::atomic<bool>											abDone { false };							/**< Set by the worker when it finishes. */
			CPeDependencies::MX_RESULT									rResult;									/**< The result. */
			bool														bOk = false;								/**< True if the analysis succeeded. */
		};

		/** A row of the dependency tree or of the unique list. */
		struct MX_VIEW_ROW {
			size_t														sNode = 0;									/**< The node. */
			size_t														sEdge = SIZE_MAX;							/**< The edge through which the node was reached, or SIZE_MAX for the root. */
			size_t														sParent = SIZE_MAX;							/**< The parent row (tree view), or SIZE_MAX. */
			uint32_t													ui32Depth = 0;								/**< The depth (tree view). */
			std::string													sKey;										/**< The path of edge indices from the root (tree view). */
			bool														bCycle = false;								/**< True if the node already appears above in the chain. */
			bool														bHasChildren = false;						/**< True if the row can be expanded. */
			bool														bExpanded = false;							/**< True if the row's children are shown. */
			bool														bMatch = true;								/**< False if the row is shown only because a descendant matches. */
		};

		/** The logical columns of the main table. */
		enum MX_COLUMN_ID : size_t {
			MX_DC_MODULE,												/**< Module / Dependency. */
			MX_DC_STATUS,												/**< Status. */
			MX_DC_MACHINE,												/**< Machine. */
			MX_DC_RELATION,												/**< Relationship. */
			MX_DC_PATH,													/**< Resolved Path / Host. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The file of the PE file. */
		std::wstring													m_wsPath;
		/** The engine (shared with the worker thread, which keeps its parse cache between runs). */
		std::shared_ptr<CPeDependencies>								m_spEngine;
		/** The running or finished analysis. */
		std::shared_ptr<MX_JOB>											m_spJob;
		/** The worker thread. */
		std::thread														m_tThread;
		/** The result of the last finished analysis. */
		CPeDependencies::MX_RESULT										m_rResult;
		/** True if m_rResult holds a successful analysis. */
		bool															m_bHaveResult = false;
		/** True if the last analysis failed. */
		bool															m_bFailed = false;
		/** True if the analysis has been started at least once. */
		bool															m_bStarted = false;
		/** True if another analysis must start once the running one stops. */
		bool															m_bRestart = false;
		/** The environment used by the last analysis. */
		CPeDependencies::MX_ENVIRONMENT									m_eEnvUsed;
		/** The selected profile in CPeDependencies::Profiles(). */
		size_t															m_sProfile = 0;
		/** True if delay-load imports are followed. */
		bool															m_bIncludeDelay = true;
		/** The view (MX_VIEW). */
		uint32_t														m_ui32View = MX_V_TREE;
		/** The Status filter (MX_STATUS_FILTER). */
		uint32_t														m_ui32StatusFilter = MX_SF_ALL;
		/** The filter text, in lower case. */
		CSecureWString													m_swsFilter;
		/** The keys of the expanded tree rows. */
		std::unordered_set<std::string>									m_sExpanded;
		/** The keys of tree rows collapsed by hand while filtering (filtering expands every path to a match). */
		std::unordered_set<std::string>									m_sFilterCollapsed;
		/** The view the columns of the main table were made for, or 0xFFFFFFFF. */
		uint32_t														m_ui32ColumnsView = 0xFFFFFFFF;
		/** The rows shown. */
		std::vector<MX_VIEW_ROW>										m_vRows;
		/** The selected row, or SIZE_MAX. */
		size_t															m_sSelRow = SIZE_MAX;
		/** The key of the selected tree row (kept across rebuilds). */
		std::string														m_sSelKey;
		/** The node of the selected row (kept across rebuilds), or SIZE_MAX. */
		size_t															m_sSelNode = SIZE_MAX;
		/** True if the tree was cut short at its row limit. */
		bool															m_bRowsTruncated = false;
		/** The lower-case searchable text of each node (built when filtering). */
		std::vector<CSecureWString>										m_vNodeHay;
		/** The lower-case searchable text of each edge (built when filtering). */
		std::vector<CSecureWString>										m_vEdgeHay;
		/** For each node, 1 if a row below it matches the filters. */
		std::vector<uint8_t>											m_vSubtreeMatch;
		/** The number of rows shown with problems. */
		size_t															m_sIssueRows = 0;
		/** The number of API set rows shown. */
		size_t															m_sApiSetRows = 0;
		/** True if the environment panel is open. */
		bool															m_bEnvOpen = false;
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;

		/** The profile drop-down. */
		CWidget *														m_pwProfile = nullptr;
		/** The Environment button. */
		CWidget *														m_pwEnvironment = nullptr;
		/** The Reanalyze button. */
		CWidget *														m_pwReanalyze = nullptr;
		/** The View drop-down. */
		CWidget *														m_pwView = nullptr;
		/** The Status drop-down. */
		CWidget *														m_pwStatus = nullptr;
		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The Include Delay-loaded check box. */
		CWidget *														m_pwDelay = nullptr;
		/** The Expand All button. */
		CWidget *														m_pwExpandAll = nullptr;
		/** The Collapse All button. */
		CWidget *														m_pwCollapseAll = nullptr;
		/** The main table. */
		CPeTable *														m_ptTable = nullptr;
		/** The action buttons (Open Module, Go to Imports, and Locate File). */
		CWidget *														m_pwButtons[3] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The Module Details contents. */
		CPePropertyGrid *												m_ppgProperties = nullptr;
		/** The table of the other inspector tabs. */
		CPeTable *														m_ptDetail = nullptr;
		/** The edges listed by the Required By tab, by row ID. */
		std::vector<size_t>												m_vDetailEdges;
		/** The environment controls (machine, context, application directory, system directory, additional directories, Known DLLs, API set schema, Cancel, and Apply). */
		CWidget *														m_pwEnv[9] = {};
		/** The labels of the environment panel and their positions, in content coordinates. */
		std::vector<std::pair<POINT, CSecureWString>>					m_vEnvLabels;

		/** The card around the toolbar, in content coordinates. */
		LSW_RECT														m_rToolbarCard = {};
		/** The card around the environment panel, in content coordinates. */
		LSW_RECT														m_rEnvCard = {};
		/** The summary tiles, in content coordinates. */
		LSW_RECT														m_rTiles[6] = {};
		/** The card around the table, in content coordinates. */
		LSW_RECT														m_rTableCard = {};
		/** The card around the inspector, in content coordinates. */
		LSW_RECT														m_rInspectorCard = {};
		/** The top of the table heading, in content coordinates. */
		int																m_iTableHeadY = 0;
		/** The top of the table footer, in content coordinates. */
		int																m_iTableFootY = 0;
		/** The top of the inspector heading, in content coordinates. */
		int																m_iInspectorHeadY = 0;
		/** The height of the toolbar controls. */
		int																m_iToolbarH = 0;
		/** The positions of the toolbar labels ("Target Environment", "View", and "Status"), in content coordinates. */
		POINT															m_ptLabels[3] = {};

		/** The function called when an action button is clicked. */
		std::function<void ( uint32_t, const std::wstring &, uint32_t )>	m_fOnAction;
		/** The function called when the selection changes. */
		std::function<void ()>											m_fOnSelChanged;
		/** The function called when an analysis finishes. */
		std::function<void ()>											m_fOnAnalyzed;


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
		 * Starts an analysis with the selected profile (cancelling a running one first).
		 **/
		void															StartAnalysis();

		/**
		 * Collects the result of a finished analysis.
		 **/
		void															FinishAnalysis();

		/**
		 * Rebuilds the rows from the result, the view, and the filters.
		 **/
		void															Rebuild();

		/**
		 * Builds the rows of the dependency tree.
		 *
		 * \param _bFiltering If true, rows are shown only on paths that lead to matches, and those paths are expanded.
		 **/
		void															BuildTree( bool _bFiltering );

		/**
		 * Builds the rows of the unique list.
		 **/
		void															BuildUnique();

		/**
		 * Fills the table from m_vRows.
		 **/
		void															FillTable();

		/**
		 * Fills the inspector for the selected row and updates the buttons.
		 **/
		void															UpdateInspector();

		/**
		 * Fills the profile drop-down from CPeDependencies::Profiles().
		 **/
		void															FillProfiles();

		/**
		 * Loads the selected profile into the environment panel.
		 **/
		void															LoadEnvironmentPanel();

		/**
		 * Reads the environment panel into the profiles (creating or updating the custom profile) and starts an analysis.
		 **/
		void															ApplyEnvironmentPanel();

		/**
		 * Opens or closes the environment panel.
		 *
		 * \param _bOpen If true, the panel is shown.
		 **/
		void															ShowEnvironmentPanel( bool _bOpen );

		/**
		 * Expands the first occurrence of every module.
		 **/
		void															ExpandAll();

		/**
		 * Selects the row that shows a module under a requester, expanding the tree along the shortest path (tree view) or selecting the requester (unique view).
		 *
		 * \param _sEdge The edge from the requester to the module.
		 **/
		void															NavigateToEdge( size_t _sEdge );

		/**
		 * Gets the status shown for a row.
		 *
		 * \param _vrRow The row.
		 * \return Returns the status (CPeDependencies::MX_STATUS).
		 **/
		uint32_t														RowStatus( const MX_VIEW_ROW &_vrRow ) const;

		/**
		 * Determines whether a row passes the Status filter and the filter text.
		 *
		 * \param _sNode The node.
		 * \param _sEdge The edge, or SIZE_MAX (the unique view checks every incoming edge).
		 * \param _ui32Status The status shown for the row.
		 * \return Returns true if the row matches.
		 **/
		bool															Matches( size_t _sNode, size_t _sEdge, uint32_t _ui32Status ) const;

		/**
		 * Builds the searchable text of the nodes and edges if it has not been built.
		 **/
		void															BuildHaystacks();

		/**
		 * Finds the shortest chain of edges from the analyzed file to a node.
		 *
		 * \param _sNode The node.
		 * \return Returns the edges, from the root.
		 **/
		std::vector<size_t>												ShortestPath( size_t _sNode ) const;

		/**
		 * Formats a chain of edges as module names.
		 *
		 * \param _vEdges The edges, from the root.
		 * \return Returns the text.
		 **/
		CSecureWString													ChainText( const std::vector<size_t> &_vEdges ) const;

		/**
		 * Gets the chain of edges that leads to a row.
		 *
		 * \param _sRow The row.
		 * \return Returns the edges, from the root.
		 **/
		std::vector<size_t>												RowChain( size_t _sRow ) const;

		/**
		 * Gets the edge Go to Imports uses for a row (an edge from the analyzed file with an import descriptor).
		 *
		 * \param _sRow The row.
		 * \return Returns the edge, or SIZE_MAX.
		 **/
		size_t															ImportEdge( size_t _sRow ) const;

		/**
		 * Gets the name of a node.
		 *
		 * \param _sNode The node.
		 * \return Returns the name.
		 **/
		CSecureWString													NodeName( size_t _sNode ) const;

		/**
		 * Gets the explanation of a row's status.
		 *
		 * \param _sRow The row.
		 * \return Returns the text.
		 **/
		CSecureWString													Diagnostic( size_t _sRow ) const;

		/**
		 * Gets the name of the selected profile.
		 *
		 * \return Returns the name.
		 **/
		CSecureWString													ProfileName() const;

		/**
		 * Gets the color of a status.
		 *
		 * \param _ui32Status The status (CPeDependencies::MX_STATUS).
		 * \return Returns the color.
		 **/
		COLORREF														StatusColor( uint32_t _ui32Status ) const;

		/**
		 * Gets the icon of a status.
		 *
		 * \param _ui32Status The status (CPeDependencies::MX_STATUS).
		 * \return Returns the Segoe MDL2 Assets glyph.
		 **/
		static wchar_t													StatusIcon( uint32_t _ui32Status );

		/**
		 * Gets the name of a search source.
		 *
		 * \param _ui32Source The source (CPeDependencies::MX_SOURCE).
		 * \return Returns the name.
		 **/
		static CSecureWString											SourceName( uint32_t _ui32Source );

		/**
		 * Gets the name of a trace outcome.
		 *
		 * \param _tsStep The step.
		 * \return Returns the name.
		 **/
		static CSecureWString											OutcomeName( const CPeDependencies::MX_TRACE_STEP &_tsStep );

		/**
		 * Gets the name of a symbol result.
		 *
		 * \param _ui32Result The result (CPeDependencies::MX_SYMBOL_RESULT).
		 * \return Returns the name.
		 **/
		static CSecureWString											SymbolResultName( uint32_t _ui32Result );

		/**
		 * Gets the text of a symbol (its name or "#ordinal").
		 *
		 * \param _sSymbol The symbol.
		 * \return Returns the text.
		 **/
		static CSecureWString											SymbolText( const CPeDependencies::MX_SYMBOL &_sSymbol );

		/**
		 * Gets the text of a combo box or edit control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

		/**
		 * Gets the width of the content area.
		 *
		 * \return Returns the width of the content area.
		 **/
		int																ContentWidth() const;

		/**
		 * Gets the top of the first card.
		 *
		 * \return Returns the top of the first card in content coordinates.
		 **/
		static int														HeaderBottom();

		/**
		 * Gets the width of a button that shows its text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Reads the filter text from the edit control.
		 **/
		void															ReadFilter();

		/**
		 * Enables or disables the toolbar controls for the current state.
		 **/
		void															UpdateToolbarState();

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called after scrolling.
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
