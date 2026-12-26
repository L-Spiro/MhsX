#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeEntropy.h"
#include "MXPeObject.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace mx {

	/**
	 * Class CPeEntropyGraph
	 * \brief Draws entropy against file offset: the curve, classification thresholds, region boundaries, a heatmap strip, a region strip, and
	 *	the selected window.  Supports hovering, clicking to select, mouse-wheel zooming, and dragging to pan.
	 **/
	class CPeEntropyGraph : public CPeControl {
	public :
		CPeEntropyGraph( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** Display modes. */
		enum MX_DISPLAY : uint32_t {
			MX_D_BOTH,													/**< Curve and heatmap. */
			MX_D_CURVE,													/**< Curve only. */
			MX_D_HEATMAP,												/**< Heatmap only. */
		};


		// == Functions.
		/**
		 * Sets the data.
		 *
		 * \param _spResult The analysis (may be null).
		 * \param _vRegions The regions.
		 **/
		void															SetData( const std::shared_ptr<const CPeEntropy::MX_RESULT> &_spResult, const std::vector<CPeEntropy::MX_REGION> &_vRegions );

		/**
		 * Sets the display options.
		 *
		 * \param _dLow The low threshold.
		 * \param _dHigh The high threshold.
		 * \param _ui32Display The display mode (MX_DISPLAY).
		 * \param _bBoundaries True to draw region boundaries.
		 **/
		void															SetOptions( double _dLow, double _dHigh, uint32_t _ui32Display, bool _bBoundaries );

		/**
		 * Sets the message shown when there is no data.
		 *
		 * \param _swsMessage The message.
		 **/
		void															SetMessage( const CSecureWString &_swsMessage );

		/**
		 * Selects a window.
		 *
		 * \param _sWindow The window, or SIZE_MAX.
		 **/
		void															SetSelection( size_t _sWindow );

		/**
		 * Highlights a range (for example the selected region or run).
		 *
		 * \param _ui64Start The first file offset.
		 * \param _ui64End The end (0 for none).
		 **/
		void															SetHighlight( uint64_t _ui64Start, uint64_t _ui64End );

		/**
		 * Sets the visible range.
		 *
		 * \param _ui64Start The first visible file offset.
		 * \param _ui64End The end of the visible range.
		 * \param _bNotify True to call the view callback.
		 **/
		void															SetView( uint64_t _ui64Start, uint64_t _ui64End, bool _bNotify );

		/**
		 * Zooms around a file offset.
		 *
		 * \param _dFactor Less than 1 to zoom in, more than 1 to zoom out.
		 * \param _ui64Center The file offset that stays in place.
		 **/
		void															Zoom( double _dFactor, uint64_t _ui64Center );

		/**
		 * Shows the whole analysis scope.
		 **/
		void															ResetZoom();

		/**
		 * Gets the first visible file offset.
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														ViewStart() const { return m_ui64View0; }

		/**
		 * Gets the end of the visible range.
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														ViewEnd() const { return m_ui64View1; }

		/**
		 * Determines whether the whole scope is visible.
		 *
		 * \return Returns true if the view is not zoomed.
		 **/
		bool															IsFullView() const;

		/**
		 * Gets the height needed for a display mode.
		 *
		 * \param _ui32Display The display mode (MX_DISPLAY).
		 * \return Returns the height in pixels.
		 **/
		static int														PreferredHeight( uint32_t _ui32Display );

		/**
		 * Draws the graph into RGB pixels.
		 *
		 * \param _iWidth The width.
		 * \param _iHeight The height.
		 * \param _ui64Start The first file offset to draw.
		 * \param _ui64End The end of the range to draw.
		 * \param _vRgb Receives rows of RGB pixels, top first.
		 * \return Returns true if the graph was drawn.
		 **/
		bool															Render( int _iWidth, int _iHeight, uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint8_t> &_vRgb );

		/**
		 * Sets the function called when a window is clicked.
		 *
		 * \param _fFunc The function (the window).
		 **/
		void															SetOnSelect( const std::function<void ( size_t )> &_fFunc ) { m_fOnSelect = _fFunc; }

		/**
		 * Sets the function called after the visible range changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnView( const std::function<void ()> &_fFunc ) { m_fOnView = _fFunc; }

		/**
		 * Sets the function called on WM_CONTEXTMENU.
		 *
		 * \param _fFunc The function (the screen position, -1 for the keyboard).
		 **/
		void															SetOnContextMenu( const std::function<void ( INT, INT )> &_fFunc ) { m_fOnContextMenu = _fFunc; }


	protected :
		// == Members.
		/** The analysis. */
		std::shared_ptr<const CPeEntropy::MX_RESULT>					m_spResult;
		/** The regions. */
		std::vector<CPeEntropy::MX_REGION>								m_vRegions;
		/** The low threshold. */
		double															m_dLow = 2.0;
		/** The high threshold. */
		double															m_dHigh = 7.5;
		/** The display mode. */
		uint32_t														m_ui32Display = MX_D_BOTH;
		/** True to draw region boundaries. */
		bool															m_bBoundaries = true;
		/** The message shown without data. */
		CSecureWString													m_swsMessage;
		/** The selected window. */
		size_t															m_sSelected = SIZE_MAX;
		/** The hovered window. */
		size_t															m_sHover = SIZE_MAX;
		/** The highlighted range. */
		uint64_t														m_ui64High0 = 0;
		/** The end of the highlighted range. */
		uint64_t														m_ui64High1 = 0;
		/** The first visible offset. */
		uint64_t														m_ui64View0 = 0;
		/** The end of the visible range. */
		uint64_t														m_ui64View1 = 0;
		/** True while the left button is down. */
		bool															m_bDown = false;
		/** True once the drag moved far enough to pan. */
		bool															m_bPanning = false;
		/** Where the drag started. */
		int																m_iDownX = 0;
		/** The view when the drag started. */
		uint64_t														m_ui64DownView0 = 0;
		/** The function called when a window is clicked. */
		std::function<void ( size_t )>									m_fOnSelect;
		/** The function called after the view changes. */
		std::function<void ()>											m_fOnView;
		/** The function called on WM_CONTEXTMENU. */
		std::function<void ( INT, INT )>								m_fOnContextMenu;


		// == Functions.
		/**
		 * Gets the plot rectangle.
		 *
		 * \param _rClient The client rectangle.
		 * \return Returns the area of the curve (or the heatmap alone).
		 **/
		LSW_RECT														PlotRect( const LSW_RECT &_rClient ) const;

		/**
		 * Converts an x coordinate to a file offset.
		 *
		 * \param _iX The x coordinate.
		 * \param _rPlot The plot rectangle.
		 * \return Returns the offset.
		 **/
		uint64_t														XToOffset( int _iX, const LSW_RECT &_rPlot ) const;

		/**
		 * Converts a file offset to an x coordinate.
		 *
		 * \param _ui64Offset The offset.
		 * \param _rPlot The plot rectangle.
		 * \return Returns the x coordinate.
		 **/
		int																OffsetToX( uint64_t _ui64Offset, const LSW_RECT &_rPlot ) const;

		/**
		 * Gets the color of a class.
		 *
		 * \param _ui8Class The class (CPeEntropy::MX_CLASS).
		 * \return Returns the color.
		 **/
		static COLORREF													ClassColor( uint8_t _ui8Class );

		/**
		 * Gets the scope of the analysis.
		 *
		 * \param _ui64Start Receives the first offset.
		 * \param _ui64End Receives the end.
		 * \return Returns true if there is a scope.
		 **/
		bool															Scope( uint64_t &_ui64Start, uint64_t &_ui64End ) const;

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_LBUTTONUP.
		 **/
		virtual LSW_HANDLED												LButtonUp( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_MOUSEMOVE.
		 **/
		virtual LSW_HANDLED												MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_MOUSELEAVE.
		 **/
		virtual LSW_HANDLED												MouseLeave() override;

		/**
		 * WM_MOUSEWHEEL.
		 **/
		virtual LSW_HANDLED												MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_CONTEXTMENU.
		 **/
		virtual LSW_HANDLED												ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;
	};

	/**
	 * Class CPeByteHistogram
	 * \brief Draws 256 bars for the byte values 0x00 to 0xFF.
	 **/
	class CPeByteHistogram : public CPeControl {
	public :
		CPeByteHistogram( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Functions.
		/**
		 * Sets the histogram.
		 *
		 * \param _hHistogram The histogram.
		 * \param _bLog True for a logarithmic scale.
		 **/
		void															SetHistogram( const CPeEntropy::MX_HISTOGRAM &_hHistogram, bool _bLog );


	protected :
		// == Members.
		/** The histogram. */
		CPeEntropy::MX_HISTOGRAM										m_hHistogram;
		/** True for a logarithmic scale. */
		bool															m_bLog = false;
		/** The hovered byte, or -1. */
		int																m_iHover = -1;


		// == Functions.
		/**
		 * Gets the plot rectangle.
		 *
		 * \param _rClient The client rectangle.
		 * \return Returns the area of the bars.
		 **/
		LSW_RECT														PlotRect( const LSW_RECT &_rClient ) const;

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * WM_MOUSEMOVE.
		 **/
		virtual LSW_HANDLED												MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_MOUSELEAVE.
		 **/
		virtual LSW_HANDLED												MouseLeave() override;
	};

	/**
	 * Class CPeEntropyPage
	 * \brief The Entropy page: Shannon entropy over sliding windows of a chosen scope, with region statistics, high- and low-entropy runs,
	 *	byte distributions, details of the selected window, and exports.  The analysis runs on a worker thread.
	 **/
	class CPeEntropyPage : public CPeControl {
	public :
		CPeEntropyPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeEntropyPage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_GO_TO_SECTION,											/**< Select a section on the Sections page (index). */
		};

		/** The tabs below the graph. */
		enum MX_TAB : size_t {
			MX_T_REGIONS,
			MX_T_RUNS,
			MX_T_DISTRIBUTION,
			MX_T_WINDOW,
		};

		/** Kinds of scopes. */
		enum MX_SCOPE_KIND : uint32_t {
			MX_SK_FILE,
			MX_SK_REGION,
			MX_SK_CUSTOM,
		};

		/** Sources of the byte distribution. */
		enum MX_DIST_SOURCE : uint32_t {
			MX_DS_WINDOW,
			MX_DS_REGION,
			MX_DS_SCOPE,
		};

		/** Run filters. */
		enum MX_RUN_FILTER : uint32_t {
			MX_RF_BOTH,
			MX_RF_HIGH,
			MX_RF_LOW,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_EXPORT												= 900,
			MX_CI_SCOPE,
			MX_CI_WINDOW,
			MX_CI_STRIDE,
			MX_CI_START,
			MX_CI_LENGTH,
			MX_CI_APPLY,
			MX_CI_LOW,
			MX_CI_HIGH,
			MX_CI_DISPLAY,
			MX_CI_BOUNDARIES,
			MX_CI_GRAPH,
			MX_CI_PREV,
			MX_CI_NEXT,
			MX_CI_ZOOM_IN,
			MX_CI_ZOOM_OUT,
			MX_CI_RESET_ZOOM,
			MX_CI_WINDOW_IN_HEX,
			MX_CI_TABS,
			MX_CI_GAPS,
			MX_CI_REGIONS,
			MX_CI_ANALYZE_REGION,
			MX_CI_REGION_IN_HEX,
			MX_CI_GO_TO_SECTION,
			MX_CI_CLASS,
			MX_CI_RUNS,
			MX_CI_ZOOM_RUN,
			MX_CI_RUN_IN_HEX,
			MX_CI_INTERPRETATION,
			MX_CI_DIST_OF,
			MX_CI_HISTOGRAM,
			MX_CI_LOG,
			MX_CI_STATS,
			MX_CI_TOP,
			MX_CI_WINDOW_GRID,
			MX_CI_HEX_PREVIEW,
			MX_CI_WINDOW_IN_HEX_2,
			MX_CI_VIEW_DIST,
		};

		/** The ID of the job timer. */
		static constexpr UINT_PTR										MX_JOB_TIMER = 0x5162;


		// == Functions.
		/**
		 * Sets the PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was prepared.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Starts the first analysis if it has not run yet.
		 **/
		void															EnsureAnalyzed();

		/**
		 * Selects the region that contains a file offset on the Regions tab, and the nearest analysis window.
		 *
		 * \param _ui64Offset The file offset.
		 **/
		void															SelectOffset( uint64_t _ui64Offset );

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selection or the running analysis.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary and the region statistics.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Types.
		/** An entry of the Scope drop-down. */
		struct MX_SCOPE {
			uint32_t													ui32Kind = MX_SK_FILE;						/**< The kind (MX_SCOPE_KIND). */
			size_t														sRegion = SIZE_MAX;							/**< The region (MX_SK_REGION). */
			CSecureWString												swsName;									/**< The name. */
		};

		/** A background analysis. */
		struct MX_JOB {
			std::atomic<bool>											abCancel { false };							/**< Set to stop. */
			std::atomic<bool>											abDone { false };							/**< Set by the worker when it finishes. */
			std::atomic<uint64_t>										aui64Progress { 0 };						/**< The bytes processed. */
			uint64_t													ui64Total = 0;								/**< The bytes to process. */
			std::wstring												wsPath;										/**< The file. */
			uint64_t													ui64FileSize = 0;							/**< The size of the file. */
			std::vector<CPeEntropy::MX_REGION>							vRegions;									/**< The regions. */
			CPeEntropy::MX_PARAMS										pParams;									/**< The parameters. */
			CPeEntropy::MX_RESULT										rResult;									/**< The result. */
		};

		/** A label drawn by the page. */
		struct MX_LABEL {
			int															iX = 0;										/**< The left (content coordinates). */
			int															iY = 0;										/**< The top. */
			int															iW = 0;										/**< The width. */
			int															iH = 0;										/**< The height. */
			CSecureWString												swsText;									/**< The text. */
			COLORREF													crColor = CLR_INVALID;						/**< The color (CLR_INVALID for the subtle color). */
			MX_FONTS													fFont = MX_F_SMALL;							/**< The font. */
			UINT														uiFormat = 0;								/**< Extra DrawText() flags (0 for a single left-aligned line). */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The regions (with statistics once calculated). */
		std::vector<CPeEntropy::MX_REGION>								m_vRegions;
		/** The window size the region statistics were calculated with (0 if none). */
		uint32_t														m_ui32StatsWindow = 0;
		/** The stride divisor the region statistics were calculated with. */
		uint32_t														m_ui32StatsDiv = 0;
		/** The histogram of the whole file. */
		CPeEntropy::MX_HISTOGRAM										m_hFile;
		/** True once the file histogram is known. */
		bool															m_bFileKnown = false;
		/** The current analysis. */
		std::shared_ptr<const CPeEntropy::MX_RESULT>					m_spResult;
		/** The runs of the current analysis. */
		std::vector<CPeEntropy::MX_RUN>									m_vRuns;
		/** The runs shown (indices into m_vRuns). */
		std::vector<size_t>												m_vShownRuns;
		/** The entries of the Scope drop-down. */
		std::vector<MX_SCOPE>											m_vScopes;
		/** The selected scope entry. */
		size_t															m_sScope = 0;
		/** The custom range. */
		uint64_t														m_ui64CustomStart = 0;
		/** The size of the custom range. */
		uint64_t														m_ui64CustomSize = 0;
		/** The window size. */
		uint32_t														m_ui32Window = 1024;
		/** The stride divisor (1, 2, or 4). */
		uint32_t														m_ui32StrideDiv = 2;
		/** The low threshold. */
		double															m_dLow = 2.0;
		/** The high threshold. */
		double															m_dHigh = 7.5;
		/** The display mode (CPeEntropyGraph::MX_DISPLAY). */
		uint32_t														m_ui32Display = CPeEntropyGraph::MX_D_BOTH;
		/** True to draw region boundaries. */
		bool															m_bBoundaries = true;
		/** True to list unassigned gaps. */
		bool															m_bGaps = false;
		/** The run filter (MX_RUN_FILTER). */
		uint32_t														m_ui32RunFilter = MX_RF_BOTH;
		/** The source of the byte distribution (MX_DIST_SOURCE). */
		uint32_t														m_ui32DistSource = MX_DS_WINDOW;
		/** True for a logarithmic histogram. */
		bool															m_bLog = false;
		/** The selected window. */
		size_t															m_sSelWindow = SIZE_MAX;
		/** The bytes of the selected window. */
		std::vector<uint8_t>											m_vWindowBytes;
		/** The window whose bytes are in m_vWindowBytes. */
		size_t															m_sBytesWindow = SIZE_MAX;
		/** The selected region. */
		size_t															m_sSelRegion = SIZE_MAX;
		/** The selected run (index into m_vRuns). */
		size_t															m_sSelRun = SIZE_MAX;
		/** True once an analysis was started. */
		bool															m_bStarted = false;
		/** The running job. */
		std::shared_ptr<MX_JOB>											m_spJob;
		/** The worker thread. */
		std::thread														m_tThread;
		/** True to start another analysis when the running one finishes. */
		bool															m_bRestart = false;
		/** The result of the last action. */
		CSecureWString													m_swsMessage;
		/** True if the last action failed. */
		bool															m_bMessageError = false;
		/** Labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** True while the page updates its own controls. */
		bool															m_bUpdating = false;

		/** Export Analysis. */
		CWidget *														m_pwExport = nullptr;
		/** The scope drop-down. */
		CWidget *														m_pwScope = nullptr;
		/** The window drop-down. */
		CWidget *														m_pwWindow = nullptr;
		/** The stride drop-down. */
		CWidget *														m_pwStride = nullptr;
		/** The custom start. */
		CWidget *														m_pwStart = nullptr;
		/** The custom length. */
		CWidget *														m_pwLength = nullptr;
		/** Apply Range. */
		CWidget *														m_pwApply = nullptr;
		/** The low threshold. */
		CWidget *														m_pwLow = nullptr;
		/** The high threshold. */
		CWidget *														m_pwHigh = nullptr;
		/** The display drop-down. */
		CWidget *														m_pwDisplay = nullptr;
		/** Region boundaries. */
		CWidget *														m_pwBoundaries = nullptr;
		/** The graph. */
		CPeEntropyGraph *												m_pegGraph = nullptr;
		/** Previous, next, zoom in, zoom out, reset zoom, and window in hex. */
		CWidget *														m_pwGraphButtons[6] = {};
		/** The tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** Show unassigned gaps. */
		CWidget *														m_pwGaps = nullptr;
		/** The region table. */
		CPeTable *														m_ptRegions = nullptr;
		/** Analyze Region, Region in Hex, and Go to Section. */
		CWidget *														m_pwRegionButtons[3] = {};
		/** The class drop-down. */
		CWidget *														m_pwClass = nullptr;
		/** The run table. */
		CPeTable *														m_ptRuns = nullptr;
		/** Zoom to Run and Run in Hex. */
		CWidget *														m_pwRunButtons[2] = {};
		/** The interpretation table. */
		CPeTable *														m_ptInterpretation = nullptr;
		/** The distribution drop-down. */
		CWidget *														m_pwDistOf = nullptr;
		/** The histogram. */
		CPeByteHistogram *												m_pbhHistogram = nullptr;
		/** Logarithmic scale. */
		CWidget *														m_pwLog = nullptr;
		/** The distribution statistics. */
		CPePropertyGrid *												m_ppgStats = nullptr;
		/** The most frequent bytes. */
		CPeTable *														m_ptTop = nullptr;
		/** The window statistics. */
		CPePropertyGrid *												m_ppgWindow = nullptr;
		/** The hex preview. */
		CPeTable *														m_ptHex = nullptr;
		/** Window in Hex and View Distribution (Selected Window tab). */
		CWidget *														m_pwWindowButtons[2] = {};

		/** The analysis card. */
		LSW_RECT														m_rToolCard = {};
		/** The graph card. */
		LSW_RECT														m_rGraphCard = {};
		/** The tab card. */
		LSW_RECT														m_rTabCard = {};
		/** The height of a native control. */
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
		 * Fills the Scope drop-down.
		 **/
		void															FillScopes();

		/**
		 * Gets the range of the selected scope.
		 *
		 * \param _ui64Start Receives the first offset.
		 * \param _ui64Size Receives the size.
		 * \return Returns true if the range is valid.
		 **/
		bool															ScopeRange( uint64_t &_ui64Start, uint64_t &_ui64Size ) const;

		/**
		 * Starts an analysis with the current settings.
		 **/
		void															StartAnalysis();

		/**
		 * Collects the result of a finished analysis.
		 **/
		void															FinishJob();

		/**
		 * Stops the running analysis and waits for the worker.
		 **/
		void															StopJob();

		/**
		 * Rebuilds the runs and refreshes everything that depends on the thresholds.
		 **/
		void															ThresholdsChanged();

		/**
		 * Selects a window.
		 *
		 * \param _sWindow The window.
		 * \param _bScroll True to scroll the graph so the window is visible.
		 **/
		void															SelectWindow( size_t _sWindow, bool _bScroll );

		/**
		 * Analyzes a file range as a custom scope, or the matching scope entry.
		 *
		 * \param _ui64Start The first offset.
		 * \param _ui64Size The size.
		 **/
		void															AnalyzeRange( uint64_t _ui64Start, uint64_t _ui64Size );

		/**
		 * Fills the Regions tab.
		 **/
		void															UpdateRegions();

		/**
		 * Fills the High / Low Regions tab.
		 **/
		void															UpdateRuns();

		/**
		 * Fills the Byte Distribution tab.
		 **/
		void															UpdateDistribution();

		/**
		 * Fills the Selected Window tab.
		 **/
		void															UpdateWindow();

		/**
		 * Fills the tab that is shown and the graph.
		 **/
		void															UpdateAll();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Reads the bytes of the selected window.
		 **/
		void															LoadWindowBytes();

		/**
		 * Gets the histogram for the Byte Distribution tab.
		 *
		 * \param _swsName Receives the name of the source.
		 * \param _hHistogram Receives the histogram.
		 * \return Returns true if the source is available.
		 **/
		bool															DistributionSource( CSecureWString &_swsName, CPeEntropy::MX_HISTOGRAM &_hHistogram );

		/**
		 * Gets the name of the region containing a range.
		 *
		 * \param _ui64Offset The first offset.
		 * \param _ui64Size The size.
		 * \return Returns the name, or "Multiple regions".
		 **/
		CSecureWString													RegionName( uint64_t _ui64Offset, uint64_t _ui64Size ) const;

		/**
		 * Gets the type text of a region.
		 *
		 * \param _rReg The region.
		 * \return Returns the text.
		 **/
		static CSecureWString											RegionType( const CPeEntropy::MX_REGION &_rReg );

		/**
		 * Gets the color of an entropy class.
		 *
		 * \param _dEntropy The entropy.
		 * \return Returns the color (CLR_INVALID for the middle class).
		 **/
		COLORREF														EntropyColor( double _dEntropy ) const;

		/**
		 * Selects the next or previous run of a class after or before the selected window.
		 *
		 * \param _ui8Class The class (CPeEntropy::MX_CLASS).
		 * \param _bNext True for the next run.
		 **/
		void															GoToRun( uint8_t _ui8Class, bool _bNext );

		/**
		 * Shows the context menu of the graph.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position.
		 **/
		void															GraphMenu( INT _iX, INT _iY );

		/**
		 * Shows the context menu of a region table.
		 *
		 * \param _ptTable The table (regions or runs).
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position.
		 * \return Returns true if the menu was shown.
		 **/
		bool															TableMenu( CPeTable * _ptTable, INT _iX, INT _iY );

		/**
		 * Gets the range and name of a table row.
		 *
		 * \param _ptTable The table.
		 * \param _ui32Id The row.
		 * \param _ui64Start Receives the first offset.
		 * \param _ui64Size Receives the size.
		 * \param _vCells Receives the cells.
		 * \return Returns true if the row exists.
		 **/
		bool															RowInfo( const CPeTable * _ptTable, uint32_t _ui32Id, uint64_t &_ui64Start, uint64_t &_ui64Size, std::vector<CSecureWString> &_vCells ) const;

		/**
		 * Copies the graph to the clipboard as a bitmap.
		 **/
		void															CopyGraphImage();

		/**
		 * Shows the export dialog and writes the export.
		 **/
		void															ExportAnalysis();

		/**
		 * Asks for a file name and writes bytes.
		 *
		 * \param _vFilters Pairs of filter names and patterns.
		 * \param _vExtensions The default extension of each filter.
		 * \param _wsDefault The default file name.
		 * \param _fData Returns the bytes for the chosen filter (0-based).
		 * \return Returns the path written, or an empty string.
		 **/
		std::wstring													SaveFile( const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFilters, const std::vector<CSecureWString> &_vExtensions,
																			const std::wstring &_wsDefault, const std::function<std::vector<uint8_t> ( uint32_t )> &_fData );

		/**
		 * Sets the message shown under the graph.
		 *
		 * \param _swsText The message.
		 * \param _bError True for an error.
		 **/
		void															SetMessage( const CSecureWString &_swsText, bool _bError );

		/**
		 * Gets the width of the content.
		 *
		 * \return Returns the width in pixels.
		 **/
		int																ContentWidth() const;

		/**
		 * Measures and optionally draws the summary under the title.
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
		 * Parses a number in decimal or hexadecimal (0x prefix, h suffix, or hexadecimal digits).
		 *
		 * \param _wsText The text.
		 * \param _ui64Value Receives the number.
		 * \return Returns true if the text is a number.
		 **/
		static bool														ParseNumber( const std::wstring &_wsText, uint64_t &_ui64Value );

		/**
		 * Parses a threshold.
		 *
		 * \param _wsText The text.
		 * \param _dValue Receives the value.
		 * \return Returns true if the text is a number from 0 to 8.
		 **/
		static bool														ParseThreshold( const std::wstring &_wsText, double &_dValue );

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
