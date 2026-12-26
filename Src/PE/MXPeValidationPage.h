#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeValidation.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace mx {

	/**
	 * Class CPeValidationPage
	 * \brief The Validation page: runs structural, consistency, and integrity checks over the whole file on a worker thread (the file is
	 *	never executed and dependencies are never loaded), and lists the results with filters, details, prerequisites, navigation to
	 *	the related pages, and exportable reports.
	 **/
	class CPeValidationPage : public CPeControl {
	public :
		CPeValidationPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeValidationPage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_GO_TO_PAGE,											/**< Show a related page (CPeValidation::MX_PAGE, target). */
		};

		/** The Show filter. */
		enum MX_SHOW : uint32_t {
			MX_SH_FINDINGS,
			MX_SH_ALL,
			MX_SH_ERRORS,
			MX_SH_WARNINGS,
			MX_SH_INFO,
			MX_SH_PASSED,
			MX_SH_NOT_EVALUATED,
			MX_SH_NOT_APPLICABLE,
		};

		/** What an export includes. */
		enum MX_INCLUDE : uint32_t {
			MX_IN_ALL,
			MX_IN_VISIBLE,
			MX_IN_FINDINGS,
			MX_IN_SELECTED,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_RUN													= 900,
			MX_CI_PROFILE,
			MX_CI_EXPORT,
			MX_CI_SHOW,
			MX_CI_CATEGORY,
			MX_CI_FIND,
			MX_CI_CLEAR,
			MX_CI_RESULTS,
			MX_CI_PREV,
			MX_CI_NEXT,
			MX_CI_DETAILS,
			MX_CI_GO_TO,
			MX_CI_OPEN_HEX,
			MX_CI_COPY,
			MX_CI_EXPORT_DETAILS,
		};


		// == Functions.
		/**
		 * Sets the PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was prepared.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Starts validation with the selected profile the first time the page is shown.
		 **/
		void															EnsureValidated();

		/**
		 * Starts validation with the selected profile, cancelling a run in progress.
		 **/
		void															RunValidation();

		/**
		 * Determines whether validation is running.
		 *
		 * \return Returns true while the worker runs.
		 **/
		bool															Running() const { return m_spJob != nullptr; }

		/**
		 * Gets the last report.
		 *
		 * \return Returns the report (empty before the first run).
		 **/
		const CPeValidation::MX_REPORT &								Report() const { return m_rReport; }

		/**
		 * Determines whether a report exists.
		 *
		 * \return Returns true once a run finished.
		 **/
		bool															HasReport() const { return m_bHasReport; }

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns the state of validation and the selected result.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the plain-text report of every result.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection or the state changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }

		/**
		 * Sets the function called after a run finishes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnFinished( const std::function<void ()> &_fFunc ) { m_fOnFinished = _fFunc; }


	protected :
		// == Enumerations.
		/** Timers. */
		enum MX_TIMERS : UINT_PTR {
			MX_JOB_TIMER												= 1,
			MX_WATCH_TIMER												= 2,
		};


		// == Types.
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

		/** A clickable card that selects another result (prerequisites and dependents). */
		struct MX_LINK {
			LSW_RECT													rRect;										/**< The card (content coordinates). */
			size_t														sResult = SIZE_MAX;							/**< The result it selects. */
			CSecureWString												swsTitle;									/**< The first line. */
			CSecureWString												swsText;									/**< The second line. */
			uint8_t														ui8Status = 0;								/**< The status (CPeValidation::MX_STATUS). */
		};

		/** A summary tile. */
		struct MX_TILE {
			LSW_RECT													rRect;										/**< The tile (content coordinates). */
			uint8_t														ui8Status = 0;								/**< The status (CPeValidation::MX_STATUS). */
		};

		/** A background run. */
		struct MX_JOB {
			std::atomic<bool>											abCancel { false };							/**< Set to stop. */
			std::atomic<bool>											abDone { false };							/**< Set by the worker when it finishes. */
			std::atomic<uint32_t>										aui32Progress { 0 };						/**< The progress (0 to 1,000). */
			std::wstring												wsPath;										/**< The file. */
			uint8_t														ui8Profile = CPeValidation::MX_P_RECOMMENDED;	/**< The profile. */
			CPeDependencies::MX_ENVIRONMENT								eEnv;										/**< The dependency-resolution environment. */
			bool														bOk = false;								/**< True if the run finished. */
			std::wstring												wsError;									/**< Why the run failed. */
			CPeValidation::MX_REPORT									rReport;									/**< The report. */
		};

		/** Identifies a result across runs. */
		struct MX_RESULT_KEY {
			uint32_t													ui32Rule = 0;								/**< The rule. */
			std::wstring												wsFinding;									/**< The finding. */
			std::wstring												wsField;									/**< The field. */
			uint64_t													ui64Offset = UINT64_MAX;					/**< The file offset. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The last report. */
		CPeValidation::MX_REPORT										m_rReport;
		/** True once a run finished. */
		bool															m_bHasReport = false;
		/** True if the file changed after the last run. */
		bool															m_bOutdated = false;
		/** The size of the file when the last run started. */
		uint64_t														m_ui64WatchSize = 0;
		/** The last-write time of the file when the last run started. */
		uint64_t														m_ui64WatchTime = 0;
		/** True if the file attributes were read when the last run started. */
		bool															m_bWatch = false;
		/** The selected profile (CPeValidation::MX_PROFILE). */
		uint8_t															m_ui8Profile = CPeValidation::MX_P_RECOMMENDED;
		/** The Show filter (MX_SHOW). */
		uint32_t														m_ui32Show = MX_SH_FINDINGS;
		/** The category filter (CPeValidation::MX_CATEGORY, or MX_C_TOTAL for all). */
		uint32_t														m_ui32Category = CPeValidation::MX_C_TOTAL;
		/** The rule filter (0 for none). */
		uint32_t														m_ui32RuleFilter = 0;
		/** The find text (lower case). */
		std::wstring													m_wsFind;
		/** The visible results. */
		std::vector<size_t>												m_vShown;
		/** The selected result, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The result to select after the next run. */
		MX_RESULT_KEY													m_rkKeep;
		/** True if m_rkKeep is valid. */
		bool															m_bKeep = false;
		/** The running job. */
		std::shared_ptr<MX_JOB>											m_spJob;
		/** The worker. */
		std::thread														m_tThread;
		/** True to start another run after the current one stops. */
		bool															m_bRestart = false;
		/** The message under the results. */
		CSecureWString													m_swsMessage;
		/** True if m_swsMessage is an error. */
		bool															m_bMessageError = false;
		/** The labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** The clickable cards. */
		std::vector<MX_LINK>											m_vLinks;
		/** The summary tiles. */
		std::vector<MX_TILE>											m_vTiles;
		/** The hovered card, or SIZE_MAX. */
		size_t															m_sHoverLink = SIZE_MAX;
		/** The hovered tile, or SIZE_MAX. */
		size_t															m_sHoverTile = SIZE_MAX;
		/** True while controls are being filled. */
		bool															m_bUpdating = false;

		/** Run Validation / Cancel. */
		CWidget *														m_pwRun = nullptr;
		/** The profile drop-down. */
		CWidget *														m_pwProfile = nullptr;
		/** Export Report. */
		CWidget *														m_pwExport = nullptr;
		/** The Show drop-down. */
		CWidget *														m_pwShow = nullptr;
		/** The category drop-down. */
		CWidget *														m_pwCategory = nullptr;
		/** The find box. */
		CWidget *														m_pwFind = nullptr;
		/** Clear. */
		CWidget *														m_pwClear = nullptr;
		/** The results. */
		CPeTable *														m_ptResults = nullptr;
		/** Previous and Next under the results. */
		CWidget *														m_pwListNav[2] = {};
		/** The details of the selected result. */
		CPePropertyGrid *												m_ppgDetails = nullptr;
		/** Previous, Next, Go to, Open in Hex, Copy, and Export Details. */
		CWidget *														m_pwDetailButtons[6] = {};

		/** The toolbar card. */
		LSW_RECT														m_rToolCard = {};
		/** The filter card. */
		LSW_RECT														m_rFilterCard = {};
		/** The results card. */
		LSW_RECT														m_rListCard = {};
		/** The details card. */
		LSW_RECT														m_rDetailCard = {};
		/** The progress bar (content coordinates; empty when idle). */
		LSW_RECT														m_rProgress = {};
		/** The height of a native control. */
		int																m_iCtrlH = 0;

		/** Called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** Called after the selection changes. */
		std::function<void ()>											m_fOnSelChanged;
		/** Called after a run finishes. */
		std::function<void ()>											m_fOnFinished;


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
		 * Collects the result of a finished run.
		 **/
		void															FinishJob();

		/**
		 * Stops the running job and waits for the worker.
		 **/
		void															StopJob();

		/**
		 * Applies the filters and fills the results table.
		 **/
		void															FillResults();

		/**
		 * Fills the details of the selected result.
		 **/
		void															UpdateDetails();

		/**
		 * Enables the buttons and updates their text.
		 **/
		void															UpdateButtons();

		/**
		 * Selects a result.
		 *
		 * \param _sResult The result, or SIZE_MAX.
		 * \param _bShow If true, the filters are relaxed so the result is visible.
		 **/
		void															SelectResult( size_t _sResult, bool _bShow );

		/**
		 * Selects the previous or next visible result.
		 *
		 * \param _iDir -1 or 1.
		 **/
		void															Step( int _iDir );

		/**
		 * Determines whether a result passes the filters.
		 *
		 * \param _sResult The result.
		 * \return Returns true if the result is shown.
		 **/
		bool															Matches( size_t _sResult ) const;

		/**
		 * Determines whether a status passes the Show filter.
		 *
		 * \param _ui8Status The status.
		 * \return Returns true if the status is shown.
		 **/
		bool															StatusShown( uint8_t _ui8Status ) const;

		/**
		 * Resets the filters.
		 **/
		void															ClearFilters();

		/**
		 * Sets the filter controls from the members.
		 **/
		void															SyncFilters();

		/**
		 * Gets the related page of a result.
		 *
		 * \param _rRes The result.
		 * \param _ui64Target Receives the target on the page.
		 * \return Returns the page (CPeValidation::MX_PAGE).
		 **/
		uint8_t															RelatedPage( const CPeValidation::MX_RESULT &_rRes, uint64_t &_ui64Target ) const;

		/**
		 * Opens the related page of a result.
		 *
		 * \param _sResult The result.
		 **/
		void															GoToPage( size_t _sResult );

		/**
		 * Selects the field of a result in Deus Hex Machina.
		 *
		 * \param _sResult The result.
		 **/
		void															OpenInHex( size_t _sResult );

		/**
		 * Gets the file offset of a result's RVA.
		 *
		 * \param _sResult The result.
		 * \param _ui64Offset Receives the file offset.
		 * \return Returns true if the RVA maps to the file.
		 **/
		bool															ReferencedOffset( size_t _sResult, uint64_t &_ui64Offset ) const;

		/**
		 * Finds the first result of a rule, preferring results that are not Passed.
		 *
		 * \param _ui32Rule The rule.
		 * \return Returns the result, or SIZE_MAX.
		 **/
		size_t															FirstOfRule( uint32_t _ui32Rule ) const;

		/**
		 * Gets the results that name a rule as their prerequisite.
		 *
		 * \param _ui32Rule The rule.
		 * \return Returns the results.
		 **/
		std::vector<size_t>												Dependents( uint32_t _ui32Rule ) const;

		/**
		 * Gets the selected results in display order.
		 *
		 * \return Returns the results.
		 **/
		std::vector<size_t>												SelectedResults() const;

		/**
		 * Gets the results an export includes.
		 *
		 * \param _ui32Include What to include (MX_INCLUDE).
		 * \return Returns the results.
		 **/
		std::vector<size_t>												ExportResults( uint32_t _ui32Include ) const;

		/**
		 * Shows the Export Report dialog.
		 *
		 * \param _ui32Include The initial Include choice (MX_INCLUDE).
		 **/
		void															ShowExport( uint32_t _ui32Include );

		/**
		 * Asks for a file and saves a report.
		 *
		 * \param _hOwner The owner of the Save As dialog.
		 * \param _ui32Format The format (CPeValidation::MX_FORMAT).
		 * \param _ui32Include What to include (MX_INCLUDE).
		 * \return Returns true if the report was saved.
		 **/
		bool															SaveReport( HWND _hOwner, uint32_t _ui32Format, uint32_t _ui32Include );

		/**
		 * Shows the results table's context menu.
		 *
		 * \param _iX The screen X (-1 for the keyboard).
		 * \param _iY The screen Y (-1 for the keyboard).
		 * \return Returns true if the menu was handled.
		 **/
		bool															ResultMenu( INT _iX, INT _iY );

		/**
		 * Copies text to the clipboard and reports it.
		 *
		 * \param _swsText The text.
		 * \param _swsWhat What was copied.
		 **/
		void															Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat );

		/**
		 * Sets the message shown under the results.
		 *
		 * \param _swsText The message.
		 * \param _bError True for an error.
		 **/
		void															SetMessage( const CSecureWString &_swsText, bool _bError );

		/**
		 * Reads the size and last-write time of the file.
		 *
		 * \param _ui64Size Receives the size.
		 * \param _ui64Time Receives the last-write time.
		 * \return Returns true if the attributes were read.
		 **/
		bool															FileStamp( uint64_t &_ui64Size, uint64_t &_ui64Time ) const;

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
		 * Gets the color of a status.
		 *
		 * \param _ui8Status The status (CPeValidation::MX_STATUS).
		 * \return Returns the color.
		 **/
		static COLORREF													StatusColor( uint8_t _ui8Status );

		/**
		 * Gets the glyph of a status.
		 *
		 * \param _ui8Status The status (CPeValidation::MX_STATUS).
		 * \return Returns the Segoe MDL2 Assets glyph.
		 **/
		static wchar_t													StatusGlyph( uint8_t _ui8Status );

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
		 * WM_MOUSEMOVE.
		 **/
		virtual LSW_HANDLED												MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_MOUSELEAVE.
		 **/
		virtual LSW_HANDLED												MouseLeave() override;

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
