#pragma once
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "../Utilities/MXUtilities.h"
#include "MXBookmarks.h"
#include "MXHexEditorInterface.h"

#include <Docking/LSWDockable.h>
#include <ListView/LSWListView.h>

#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * What the Bookmarks window needs from the Hex Editor: the bookmarks of the current tab and ways to show, edit, and remove
	 *	them.
	 **/
	class CBookmarksHost {
	public :
		virtual ~CBookmarksHost() {}


		// == Functions.
		/**
		 * Gets the bookmarks of the current tab.
		 *
		 * \param _pheiSource Receives the data of the current tab (nullptr if no tab is open).
		 * \param _ui64Revision Receives a number that changes whenever any bookmarks change.
		 * \return Returns the bookmarks, or nullptr if no tab is open.
		 **/
		virtual const std::vector<CBookmarks::MX_BOOKMARK> *				BookmarksList( const CHexEditorInterface * &_pheiSource, uint64_t &_ui64Revision ) = 0;

		/**
		 * Reads the bytes of a bookmark of the current tab (at most enough for the values shown).
		 *
		 * \param _sIdx The index of the bookmark.
		 * \param _vData Receives the bytes.
		 * \return Returns true if any bytes were read.
		 **/
		virtual bool														BookmarksRead( size_t _sIdx, std::vector<uint8_t> &_vData ) = 0;

		/**
		 * Gets the starting address of the current view (the number added to the addresses shown).
		 *
		 * \return Returns the starting address.
		 **/
		virtual uint64_t													BookmarksStartingAddress() = 0;

		/**
		 * Gets the color in which bookmarks without custom colors are drawn.
		 *
		 * \return Returns the background color of bookmarks (MX_RGBA()).
		 **/
		virtual COLORREF													BookmarksDefaultColor() = 0;

		/**
		 * Selects a bookmark of the current tab in the hex editor.
		 *
		 * \param _sIdx The index of the bookmark.
		 **/
		virtual void														BookmarksGoTo( size_t _sIdx ) = 0;

		/**
		 * Shows the Edit Bookmark dialog for a bookmark of the current tab.
		 *
		 * \param _sIdx The index of the bookmark.
		 **/
		virtual void														BookmarksEdit( size_t _sIdx ) = 0;

		/**
		 * Removes bookmarks of the current tab.
		 *
		 * \param _vIdx The indices of the bookmarks.
		 **/
		virtual void														BookmarksDelete( const std::vector<size_t> &_vIdx ) = 0;

		/**
		 * Removes every bookmark of the current tab.
		 **/
		virtual void														BookmarksClear() = 0;
	};


	/**
	 * The list of the Bookmarks window.  It draws the Color column in the color of each bookmark.
	 **/
	class CBookmarksListView : public lsw::CListView {
	public :
		CBookmarksListView( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * The WM_NOTIFY -> NM_CUSTOMDRAW -> CDDS_ITEMPREPAINT handler.  Asks for the sub-items to be drawn one by one.
		 *
		 * \param _lpcdParm The notification.
		 * \return Returns the custom-draw flags.
		 **/
		virtual DWORD														Notify_CustomDraw_ItemPrePaint( LPNMLVCUSTOMDRAW _lpcdParm );

		/**
		 * The WM_NOTIFY -> NM_CUSTOMDRAW -> CDDS_ITEMPREPAINT | CDDS_SUBITEM handler.  Draws a swatch of the color of the bookmark in
		 *	the Color column.
		 *
		 * \param _lpcdParm The notification.
		 * \return Returns the custom-draw flags.
		 **/
		virtual DWORD														Notify_CustomDraw_ItemPrePaintSubItem( LPNMLVCUSTOMDRAW _lpcdParm );

		/**
		 * Handles LVN_ITEMCHANGED.  A newly focused bookmark is selected in the hex editor.
		 *
		 * \param _lplvParm The notification.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Notify_ItemChanged( LPNMLISTVIEW _lplvParm );

		/**
		 * Sorting does not apply (the bookmarks are in the order they were added).
		 *
		 * \param _iSubItem The column clicked.
		 * \return Returns FALSE.
		 **/
		virtual BOOL														SortItems( INT /*_iSubItem*/ ) { return FALSE; }


	protected :
		// == Members.
		/** The text color of the item being drawn. */
		COLORREF															m_crText = CLR_DEFAULT;
		/** The background color of the item being drawn. */
		COLORREF															m_crTextBk = CLR_DEFAULT;


	private :
		/** The parent object. */
		typedef lsw::CListView												CParent;
	};


	/**
	 * The Bookmarks window: a dockable list of the bookmarks of the current tab (Name, Value, Start, Size, Type, and Color).
	 *	Clicking a bookmark selects it in the hex editor; double-clicking it edits it; Delete removes it.
	 **/
	class CBookmarksWindow : public lsw::CDockable {
	public :
		CBookmarksWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CBookmarksWindow();


		// == Functions.
		/**
		 * Handles WM_INITDIALOG.  Sets up the list and starts watching the bookmarks.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													InitDialog();

		/**
		 * Handles WM_CONTEXTMENU.  Shows the Bookmarks menu.
		 *
		 * \param _pwControl The control that was right-clicked.
		 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													ContextMenu( CWidget * _pwControl, INT _iX, INT _iY );

		/**
		 * Handles WM_TIMER.  Updates the list when the bookmarks or their values change.
		 *
		 * \param _uiptrId The timer identifier.
		 * \param _tpProc The timer callback, if any.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc );

		/**
		 * Handles WM_NOTIFY -> NM_DBLCLK.  Edits the bookmark that was double-clicked.
		 *
		 * \param _phHdr The notification.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													DblClk( const LPNMITEMACTIVATE _phHdr );
		using lsw::CWidget::DblClk;

		/**
		 * Returns the desired width when first docking into a vertical split.
		 *
		 * \return Returns the desired width in pixels.
		 **/
		virtual INT															PreferredDockWidth() { return 420; }

		/**
		 * Returns the desired height when first docking into a horizontal split.
		 *
		 * \return Returns the desired height in pixels.
		 **/
		virtual INT															PreferredDockHeight() { return 180; }

		/**
		 * Sets the object that supplies the bookmarks.
		 *
		 * \param _pbhHost The host.
		 **/
		void																SetHost( CBookmarksHost * _pbhHost );

		/**
		 * Updates the list if the bookmarks changed, and the values.
		 *
		 * \param _bForce If true, the list is rebuilt even if the bookmarks did not change.
		 **/
		void																Refresh( bool _bForce = false );

		/**
		 * Called when an item of the list changes state.  A newly focused bookmark is selected in the hex editor.
		 *
		 * \param _lplvParm The notification.
		 **/
		void																ItemChanged( LPNMLISTVIEW _lplvParm );

		/**
		 * Gets the color of the Color column of a row.
		 *
		 * \param _iRow The row.
		 * \return Returns the color (RGB()).
		 **/
		COLORREF															RowColor( int _iRow ) const;

		/**
		 * Determines whether the keyboard focus is in the window.
		 *
		 * \return Returns true if the window or one of its children has the focus.
		 **/
		bool																HasFocus() const;


	protected :
		// == Enumerations.
		/** Menu commands. */
		enum MX_BOOKMARKS_COMMANDS : UINT {
			MX_BKC_GO_TO													= 100,
			MX_BKC_EDIT,
			MX_BKC_DELETE,
			MX_BKC_CLEAR,
		};

		/** The columns. */
		enum MX_COLUMNS : int {
			MX_COL_NAME,
			MX_COL_VALUE,
			MX_COL_START,
			MX_COL_SIZE,
			MX_COL_TYPE,
			MX_COL_COLOR,
		};


		// == Members.
		/** Supplies the bookmarks. */
		CBookmarksHost *													m_pbhHost = nullptr;
		/** The data whose bookmarks are shown. */
		const CHexEditorInterface *											m_pheiSource = nullptr;
		/** The revision of the bookmarks shown. */
		uint64_t															m_ui64Revision = 0;
		/** Was a revision shown? */
		bool																m_bHaveRevision = false;
		/** The starting address used for the addresses shown. */
		uint64_t															m_ui64Bias = 0;
		/** The colors of the rows. */
		std::vector<COLORREF>												m_vColors;
		/** The text shown in the Value column of each row. */
		std::vector<std::wstring>											m_vValues;
		/** The refresh timer. */
		CUtilities::MX_TIMER												m_tRefresh;
		/** True while the list is being changed by the window (its changes are not shown in the hex editor). */
		bool																m_bUpdating = false;


		// == Functions.
		/**
		 * Gets the list view.
		 *
		 * \return Returns the list view, or nullptr.
		 **/
		CListView *															ListView();

		/**
		 * Gets the focused row.
		 *
		 * \return Returns the focused row, or -1.
		 **/
		int																	FocusedRow();

		/**
		 * Gets the selected rows.
		 *
		 * \return Returns the indices of the selected rows.
		 **/
		std::vector<size_t>													SelectedRows();

		/**
		 * Gets the text of the Value column of a bookmark.
		 *
		 * \param _sIdx The index of the bookmark.
		 * \param _bBookmark The bookmark.
		 * \return Returns the text.
		 **/
		std::wstring														ValueOf( size_t _sIdx, const CBookmarks::MX_BOOKMARK &_bBookmark );

		/**
		 * The window procedure of the list (a click on the focused row selects its bookmark again; Enter selects the bookmark in the
		 *	hex editor; Delete removes the selected bookmarks).
		 *
		 * \param _hWnd The list.
		 * \param _uMsg The message.
		 * \param _wParam The message's WPARAM.
		 * \param _lParam The message's LPARAM.
		 * \param _uIdSubclass The ID of the subclass.
		 * \param _dwRefData The window (CBookmarksWindow *).
		 * \return Returns the result of the message.
		 **/
		static LRESULT CALLBACK												ListSubclassProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData );


	private :
		/** The parent object. */
		typedef lsw::CDockable												CParent;
	};

}	// namespace mx
