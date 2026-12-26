#pragma once

#include "MXPeAddressMap.h"
#include "MXPeCompare.h"
#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace mx {

	/**
	 * Class CPeComparePage
	 * \brief The File Comparison page: compares this file with another file (an open tab or any file on disk) structurally and byte
	 *	by byte on a worker thread, and lists the differences, the section pairs, and the differing byte runs.
	 **/
	class CPeComparePage : public CPeControl {
	public :
		CPeComparePage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeComparePage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes of this file in Deus Hex Machina (file offset, size). */
			MX_A_RANGE_IN_OTHER_HEX,									/**< Select bytes of the other file in Deus Hex Machina (file offset, size). */
			MX_A_OPEN_OTHER,											/**< Open the other file in PE Works. */
			MX_A_SECTION,												/**< Show a section of this file on the Sections page (index). */
		};

		/** The tabs. */
		enum MX_TABS : size_t {
			MX_T_DIFFERENCES,
			MX_T_SECTIONS,
			MX_T_BYTES,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_OTHER													= 900,
			MX_CI_BROWSE,
			MX_CI_COMPARE,
			MX_CI_OPEN_OTHER,
			MX_CI_TABS,
			MX_CI_SHOW,
			MX_CI_CATEGORY,
			MX_CI_NOISE,
			MX_CI_FIND,
			MX_CI_ITEMS,
			MX_CI_DETAILS,
			MX_CI_HEX_THIS,
			MX_CI_HEX_OTHER,
			MX_CI_COPY,
			MX_CI_SECTIONS,
			MX_CI_RUNS,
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
		 * Compares this file with another file.
		 *
		 * \param _wsPath The other file.
		 **/
		void															CompareWith( const std::wstring &_wsPath );

		/**
		 * Gets the path of the other file of the last comparison.
		 *
		 * \return Returns the path, or an empty string.
		 **/
		const std::wstring &											OtherPath() const { return m_wsOtherPath; }

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns the state of the comparison.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary, the differences, the sections, and the byte runs.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function that lists the files open in other tabs.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetPathProvider( const std::function<std::vector<std::wstring> ()> &_fFunc ) { m_fPaths = _fFunc; }

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the state changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Enumerations.
		/** Timers. */
		enum MX_TIMERS : UINT_PTR {
			MX_JOB_TIMER												= 1,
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

		/** A summary tile. */
		struct MX_TILE {
			LSW_RECT													rRect;										/**< The tile (content coordinates). */
			uint8_t														ui8Status = 0;								/**< The status (CPeCompare::MX_STATUS). */
		};

		/** A background comparison. */
		struct MX_JOB {
			std::atomic<bool>											abCancel { false };							/**< Set to stop. */
			std::atomic<bool>											abDone { false };							/**< Set by the worker when it finishes. */
			std::atomic<uint32_t>										aui32Progress { 0 };						/**< The progress (0 to 1,000). */
			std::wstring												wsPathA;									/**< This file. */
			std::wstring												wsPathB;									/**< The other file. */
			std::shared_ptr<CPeObject>									spA;										/**< This file, loaded by the worker. */
			std::shared_ptr<CPeObject>									spB;										/**< The other file, loaded by the worker. */
			bool														bOk = false;								/**< True if the comparison finished. */
			std::wstring												wsError;									/**< Why it failed. */
			CPeCompare::MX_RESULT										rResult;									/**< The result. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The other file of the last comparison. */
		std::wstring													m_wsOtherPath;
		/** The last result. */
		CPeCompare::MX_RESULT											m_rResult;
		/** True once a comparison finished. */
		bool															m_bHasResult = false;
		/** This file, as compared. */
		std::shared_ptr<CPeObject>										m_spA;
		/** The other file, as compared. */
		std::shared_ptr<CPeObject>										m_spB;
		/** The address map of this file. */
		CPeAddressMap													m_amA;
		/** The address map of the other file. */
		CPeAddressMap													m_amB;
		/** The running job. */
		std::shared_ptr<MX_JOB>											m_spJob;
		/** The worker. */
		std::thread														m_tThread;
		/** The shown items. */
		std::vector<size_t>												m_vShown;
		/** The selected item, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** True to show every item, not only differences. */
		bool															m_bShowAll = false;
		/** The category filter (CPeCompare::MX_CATEGORY, or MX_C_TOTAL for all). */
		uint32_t														m_ui32Category = CPeCompare::MX_C_TOTAL;
		/** True to hide values that differ on every build. */
		bool															m_bHideNoise = false;
		/** The status shown by the tiles (CPeCompare::MX_STATUS, or MX_S_TOTAL for the Show filter). */
		uint32_t														m_ui32Status = CPeCompare::MX_S_TOTAL;
		/** The find text (lower case). */
		std::wstring													m_wsFind;
		/** The message under the toolbar. */
		CSecureWString													m_swsMessage;
		/** True if m_swsMessage is an error. */
		bool															m_bMessageError = false;
		/** The labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** The summary tiles. */
		std::vector<MX_TILE>											m_vTiles;
		/** The hovered tile, or SIZE_MAX. */
		size_t															m_sHoverTile = SIZE_MAX;
		/** The toolbar card. */
		LSW_RECT														m_rToolCard = {};
		/** The results card. */
		LSW_RECT														m_rCard = {};
		/** The progress bar (content coordinates; empty when idle). */
		LSW_RECT														m_rProgress = {};
		/** True while controls are being filled. */
		bool															m_bUpdating = false;

		/** The other file. */
		CWidget *														m_pwOther = nullptr;
		/** Browse. */
		CWidget *														m_pwBrowse = nullptr;
		/** Compare / Cancel. */
		CWidget *														m_pwCompare = nullptr;
		/** Open Other in PE Works. */
		CWidget *														m_pwOpenOther = nullptr;
		/** The tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** Differences only, or every item. */
		CWidget *														m_pwShow = nullptr;
		/** The category filter. */
		CWidget *														m_pwCategory = nullptr;
		/** Hide build-specific values. */
		CWidget *														m_pwNoise = nullptr;
		/** The find box. */
		CWidget *														m_pwFind = nullptr;
		/** The items. */
		CPeTable *														m_ptItems = nullptr;
		/** The details of the selected item. */
		CPePropertyGrid *												m_ppgDetails = nullptr;
		/** Open in Hex, Open Other in Hex, and Copy. */
		CWidget *														m_pwDetailButtons[3] = {};
		/** The section pairs. */
		CPeTable *														m_ptSections = nullptr;
		/** The byte runs. */
		CPeTable *														m_ptRuns = nullptr;

		/** Lists the files open in other tabs. */
		std::function<std::vector<std::wstring> ()>						m_fPaths;
		/** Called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** Called after the state changes. */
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
		 * Fills the list of files to compare with.
		 **/
		void															FillChoices();

		/**
		 * Collects the result of a finished comparison.
		 **/
		void															FinishJob();

		/**
		 * Stops the running job and waits for the worker.
		 **/
		void															StopJob();

		/**
		 * Applies the filters and fills the items table.
		 **/
		void															FillItems();

		/**
		 * Fills the sections and byte-run tables.
		 **/
		void															FillTables();

		/**
		 * Fills the details of the selected item.
		 **/
		void															UpdateDetails();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Determines whether an item passes the filters.
		 *
		 * \param _sItem The item.
		 * \return Returns true if the item is shown.
		 **/
		bool															Matches( size_t _sItem ) const;

		/**
		 * Asks for the other file.
		 **/
		void															Browse();

		/**
		 * Selects bytes of one of the files in Deus Hex Machina.
		 *
		 * \param _bOther True for the other file.
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The number of bytes.
		 **/
		void															OpenHex( bool _bOther, uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Shows a context menu for a table.
		 *
		 * \param _ptTable The table.
		 * \param _iX The screen X (-1 for the keyboard).
		 * \param _iY The screen Y (-1 for the keyboard).
		 * \return Returns true if the menu was handled.
		 **/
		bool															TableMenu( CPeTable * _ptTable, INT _iX, INT _iY );

		/**
		 * Reads up to 8 bytes as hexadecimal text.
		 *
		 * \param _poPe The file.
		 * \param _ui64Offset The file offset.
		 * \param _ui64Length The number of bytes wanted.
		 * \return Returns the bytes, followed by an ellipsis if there are more.
		 **/
		static CSecureWString											BytesText( const CPeObject &_poPe, uint64_t _ui64Offset, uint64_t _ui64Length );

		/**
		 * Gets the color of a status.
		 *
		 * \param _ui8Status The status (CPeCompare::MX_STATUS).
		 * \return Returns the color.
		 **/
		static COLORREF													StatusColor( uint8_t _ui8Status );

		/**
		 * Gets the file name of a path.
		 *
		 * \param _wsPath The path.
		 * \return Returns the part after the last separator.
		 **/
		static std::wstring												FileName( const std::wstring &_wsPath );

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
