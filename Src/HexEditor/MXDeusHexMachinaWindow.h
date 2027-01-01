#pragma once

#include "../ExpEval/MXExpEvalWindow.h"
#include "../Layouts/MXDeuHexMachinaWindowLayout.h"
#include "../Layouts/MXEditBytesLayout.h"
#include "../Layouts/MXExportHexLayout.h"
#include "../Layouts/MXFindLayout.h"
#include "../Layouts/MXFindStringsLayout.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Layouts/MXNumberInputLayout.h"
#include "../MXMhsX.h"
#include "../Options/MXUiState.h"
#include "../Strings/MXStringDecoder.h"
#include "MXAddressColors.h"
#include "MXBookmarks.h"
#include "MXBookmarksWindow.h"
#include "MXEmulatorBar.h"
#include "MXFindResults.h"
#include "MXFindResultsWindow.h"
#include "MXHexEditorControl.h"
#include "MXHexEditorControlHost.h"
#include "MXHexEditorInterface.h"
#include "MXInspector.h"
#include "MXInspectorWindow.h"

#include <ImageList/LSWImageList.h>
#include <Images/LSWBitmap.h>
#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>
#include <MultiSplitter/LSWMultiSplitter.h>
#include <StatusBar/LSWStatusBar.h>
#include <Tab/LSWTab.h>
#include <TreeListView/LSWTreeListView.h>

#include <filesystem>
#include <functional>

using namespace lsw;

namespace mx {

	class CHexEditorFile;
	
	class CWindowMemHack;

	class CDeusHexMachinaWindow : public lsw::CMainWindow, CHexEditorControlHost, CInspectorHost, CFindResultsHost, CBookmarksHost {
	public :
		CDeusHexMachinaWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CDeusHexMachinaWindow();


		// == Enumerations.
		// Images.
		enum MX_IMAGES {
			MX_I_NEW,
			MX_I_OPENFILE,
			MX_I_CURPROC,
			MX_I_SAVE,
			MX_I_SAVEAS,
			MX_I_SAVEALL,
			MX_I_CLOSE,

			MX_I_CUT,
			MX_I_COPY,
			MX_I_PASTE,
			MX_I_UNDO,
			MX_I_REDO,

			MX_I_FIND,
			MX_I_GOTO,

			MX_I_EXP,
			MX_I_COMPARE,
			MX_I_HISTOGRAM,

			MX_I_TOTAL,
		};

		// Menus.
		enum MX_MENUS {
			MX_M_CONTEXT_MENU						= 200,
			MX_M_CONTEXT_SELECT,																	/**< The context menu's Select submenu. */
			MX_M_CONTEXT_SELECT_ITEM,																/**< The context menu's item that opens the Select submenu. */
		};

		// Status bar parts.
		enum MX_STATUS_BAR {
			MX_SB_MESSAGE,
			MX_SB_POSITION_START,
			MX_SB_VALUE_SEL,
			MX_SB_FILE_SIZE,
			MX_SB_VIEW_TYPE,
			MX_SB_CHAR_SET,
			MX_SB_ENDIAN,
			MX_SB_CLIPBOARD,
			MX_SB_INSERT_OVERWRITE,

			MX_SB_TOTAL
		};

		/** Status-bar formats of positions, sizes, and selection sizes (in the order of the View -> Status Bar menus). */
		enum MX_STATUS_FMT : uint32_t {
			MX_SBF_BYTE_HEX,
			MX_SBF_BYTE_DEC,
			MX_SBF_BYTE_DEC_HEX,
			MX_SBF_BYTE_OCT,
			MX_SBF_LINE_DEC,
			MX_SBF_SHORT_HEX,
			MX_SBF_SHORT_DEC,
			MX_SBF_TOTAL
		};

		/** Status-bar formats of the byte at the caret (in the order of the View -> Status Bar -> Byte Value Format menu). */
		enum MX_STATUS_VALUE_FMT : uint32_t {
			MX_SBV_DEC,
			MX_SBV_HEX,
			MX_SBV_DEC_HEX,
			MX_SBV_DEC_HEX_BIN,
			MX_SBV_NONE,
			MX_SBV_TOTAL
		};


		// == Functions.
		// WM_INITDIALOG.
		virtual LSW_HANDLED							InitDialog();

		/**
		 * Handles WM_COMMAND dispatch.
		 * \brief Routes command notifications from menus, accelerators, or child controls.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator; otherwise a control notification code.
		 * \param _wId The identifier for the command or control.
		 * \param _pwSrc The source control for control notifications; otherwise nullptr.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * Custom user-defined message handler.
		 * \brief Handles WM_USER and other private messages.
		 *
		 * \param _uMsg Message identifier.
		 * \param _wParam WPARAM data.
		 * \param _lParam LPARAM data.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							CustomPrivateMsg( UINT _uMsg, WPARAM _wParam, LPARAM /*_lParam*/ );

		// WM_COMMAND from menu.
		virtual LSW_HANDLED							MenuCommand( WORD _wId );

		/**
		 * Handles WM_CONTEXTMENU.  Right-clicking the hex editor shows its context menu.
		 *
		 * \param _pwControl The control that was right-clicked.
		 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							ContextMenu( CWidget * _pwControl, INT _iX, INT _iY );

		/**
		 * Shows the hex editor's context menu.  Called by the hex control itself when it gets WM_CONTEXTMENU.
		 *
		 * \param _pwControl The hex control.
		 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \return Returns true if a menu was shown.
		 **/
		virtual bool								ShowHexContextMenu( lsw::CWidget * _pwControl, INT _iX, INT _iY );

		// WM_CLOSE.
		virtual LSW_HANDLED							Close();

		/**
		 * Handles WM_DESTROY.  The positions and arrangement of the window are stored in the settings (when the window is closed
		 *	by itself; when MHS X closes, the main window stores them first).
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED							Destroy();

		/**
		 * Makes every hex control stop using its file and forgets the controls (when they are about to be destroyed).
		 **/
		void										ReleaseEditors();

		/**
		 * Stores the position and arrangement of the window, its dockables, and the Inspector settings in the settings.
		 **/
		void										CaptureUiState();

		/**
		 * Stores the fonts, colors, and view settings of the Hex Editor.
		 *
		 * \param _hsSettings Receives the settings.
		 **/
		void										CaptureHexSettings( CUiState::MX_HEX_SETTINGS &_hsSettings ) const;

		/**
		 * Applies the saved colors and view settings of the Hex Editor (before any views are created).
		 **/
		void										ApplyHexSettings();

		/**
		 * Applies a saved font to one of the Hex Editor's fonts.  If the saved font cannot be created, the default font is used.
		 *
		 * \param _fsSet The font to change.
		 * \param _sfFont The saved font.
		 **/
		void										ApplySavedFont( CHexEditorControl::MX_FONT_SET &_fsSet, const CUiState::MX_SAVED_FONT &_sfFont );

		/**
		 * Stores one of the Hex Editor's fonts.
		 *
		 * \param _fsSet The font.
		 * \param _sfFont Receives the font.
		 **/
		static void									CaptureFont( const CHexEditorControl::MX_FONT_SET &_fsSet, CUiState::MX_SAVED_FONT &_sfFont );

		/**
		 * Gets the dockables the window can have, with the ones that are open.
		 *
		 * \return Returns the control IDs of the dockables and the dockables (nullptr for the ones that are closed).
		 **/
		std::vector<CUiState::MX_KNOWN_DOCKABLE>	KnownDockables();

		/**
		 * Rebuilds File -> Open Recent from the recent files, if a menu is the File menu.
		 *
		 * \param _hMenu The menu being opened.
		 **/
		void										UpdateRecentMenu( HMENU _hMenu );

		// WM_ERASEBKGND.
		virtual LSW_HANDLED							EraseBkgnd( HDC _hDc );

		/**
		 * Handles WM_SETFOCUS.
		 * \brief Notified when the window receives keyboard focus.
		 *
		 * \param _hPrevFocus The window that previously had focus.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							SetFocus( HWND /*_hPrevFocus*/ ) override;

		// Determines if the control is focused or not.
		virtual bool								IsFocused() { return GetFocus(); }

		/**
		 * Handles WM_KILLFOCUS.
		 * \brief Notified when the window loses keyboard focus.
		 *
		 * \param _hNewFocus The window receiving focus (may be NULL).
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							KillFocus( HWND /*_hNewFocus*/ ) override;

		/**
		 * Notification for when a child tab changes its selection.
		 * 
		 * \param param _pwTab Pointer to the tab control.
		 * \param _iTab Zero-based tab index that was selected.
		 * \param _lpnHdr Contains information about the notification message.
		 */
		virtual void								TabSelChanged( CWidget * _pwTab, int _iTab, LPNMHDR _lpnHdr ) override;

		/**
		 * The WM_KEYDOWN handler.
		 *
		 * \param _uiKeyCode The virtual-key code of the nonsystem key.
		 * \param _uiFlags The repeat count, scan code, extended-key flag, context code, previous key-state flag, and transition-state flag.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							KeyDown( UINT _uiKeyCode, UINT _uiFlags );

		// Translate a child's tooltip text.
		virtual std::wstring						TranslateTooltip( const std::string &_sText ) { 
			return CStringDecoder::DecodeToWString( _sText.c_str(), _sText.size() );
		}

		// Gets the status bar.
		CStatusBar *								StatusBar();

		// Gets the status bar.
		const CStatusBar *							StatusBar() const;

		// Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
		virtual const LSW_RECT						VirtualClientRect( const CWidget * pwChild ) const;

		/**
		 * WM_SIZE.  Places the emulator band before the other children are laid out.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width of the client area.
		 * \param _lHeight The new height of the client area.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED							Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		// Informs tha a child tab closed one of it headers.
		virtual void								ChildTabClosed( CWidget * _pwChild, INT _iTab );

		/**
		 * Asked before a tab is closed with its close box.  Offers to save a modified file.
		 *
		 * \param _pwChild The tab control.
		 * \param _iTab The tab being closed.
		 * \return Returns false to keep the tab open.
		 */
		virtual bool								ChildTabClosing( CWidget * _pwChild, INT _iTab ) override;

		/**
		 * Asked when a tab header is right-clicked (or its menu is opened with the keyboard).  Shows the tab's menu.
		 *
		 * \param _pwChild The tab control.
		 * \param _iTab The index of the tab whose menu is requested.
		 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \return Returns true if a menu was shown.
		 */
		virtual bool								ChildTabContextMenu( CWidget * _pwChild, INT _iTab, INT _iX, INT _iY ) override;

		// Gets the multi-splitter.
		CMultiSplitter *							MultiSplitter() {
			return static_cast<CMultiSplitter *>(FindChild( Layout::MX_W_MAIN_SPLITTER ));
		}

		// Gets the main tab.
		CTab *										Tab() {
			return static_cast<CTab *>(FindChild( Layout::MX_W_TABS ));
		}

		/** The kinds of file File > New creates. */
		enum MX_NEW_FILE {
			MX_NF_TEXT,																		/**< A text file. */
			MX_NF_HEX,																		/**< A binary file, edited as hex. */
			MX_NF_UNICODE,																	/**< A UTF-16 (little-endian) text file, starting with a byte-order mark. */
			MX_NF_UTF8,																		/**< A UTF-8 text file. */
			MX_NF_C,																		/**< A C/C++ source file. */
			MX_NF_HTML,																		/**< An HTML file. */
			MX_NF_PHP,																		/**< A PHP file. */
			MX_NF_XML,																		/**< An XML file. */
		};

		/**
		 * Creates a new, untitled file in a new tab.
		 *
		 * \param _nfType The kind of file.
		 * \return Returns true if the file was created.
		 **/
		bool										NewFile( MX_NEW_FILE _nfType );

		/**
		 * Performs a Save As operation on the current file.
		 **/
		void										SaveAs();

		/**
		 * Performs a Save operation on the current file (Save As if it has never been saved).
		 **/
		void										Save();

		/**
		 * Saves a file.  An untitled file, or Save As, asks for a path.  A read-only file can only be saved under another name, after
		 *	which the tab edits the new file.
		 *
		 * \param _sIdx The tab.
		 * \param _bAs If true, asks for a new path (Save As).
		 * \return Returns true if the file was saved; false if it failed or was cancelled.
		 **/
		bool										SaveTab( size_t _sIdx, bool _bAs );

		/**
		 * Writes a copy of the current file without changing which file is being edited.
		 **/
		void										SaveACopy();

		/**
		 * Writes the selected bytes (a file's or a process's) to a new file.
		 **/
		void										SaveSelection();

		/**
		 * Saves every modified file (read-only files are skipped).
		 **/
		void										SaveAll();

		/**
		 * Discards the current file's unsaved changes and reloads it from disk.
		 **/
		void										RevertRefresh();

		/**
		 * Renames the current file on disk.
		 **/
		void										RenameFile();

		/**
		 * Closes the current file and permanently deletes it from disk.
		 **/
		void										DeleteCurrentFile();

		/**
		 * Offers to save every modified file, as before closing them all.
		 *
		 * \return Returns false if the user cancelled (or a save failed), in which case nothing should be closed.
		 **/
		bool										QueryCloseAll();

		// Performs an Open operation.
		void										Open();

		// Performs an Open operation.
		void										Open( const std::filesystem::path &_pPath );

		/**
		 * Opens a file (or switches to its tab if it is already open), selects a range of bytes, scrolls to it, and brings the window to the front.
		 *
		 * \param _pPath The file.
		 * \param _ui64Start The first byte to select.
		 * \param _ui64Size The number of bytes to select.
		 * \return Returns true if the file is shown and the range was selected.
		 **/
		bool										OpenAndSelect( const std::filesystem::path &_pPath, uint64_t _ui64Start, uint64_t _ui64Size );

		// Handles opening a process via the Open Process dialog (returns true if a process was actually opened).
		bool										OpenProcess();

		/**
		 * Makes every tab follow the emulation mode of its process (called when the mode of MHS X's process changes elsewhere).
		 **/
		void										EmulationChanged();

		// Handles opening the current process (opens the Open Process dialog if necessary) (returns true if a process was actually opened).
		bool										OpenCurProcess( uint64_t _ui64StartAddress = UINT64_MAX );

		/**
		 * Shows MHS X's process: selects the first tab that shows it, or opens a tab for it if there is none.  Never asks to open a
		 *	process.
		 *
		 * \return Returns true if a tab shows the process.
		 **/
		bool										ShowCurProcess();

		// Closes the active tab.
		void										CloseTab();

		/**
		 * Offers to save a tab's file if it is modified, as before closing it.
		 *
		 * \param _sIdx The tab.
		 * \return Returns false if the user cancelled (or the save failed), in which case the tab should stay open.
		 **/
		bool										QueryCloseTab( size_t _sIdx );

		/**
		 * Closes a tab without asking anything.
		 *
		 * \param _sIdx The tab.
		 **/
		void										RemoveTab( size_t _sIdx );

		// Close all tabs.
		void										CloseAllTabs();

		/**
		 * Closes every tab but the current one (Close All Except This).  Modified files are offered to be saved first; cancelling
		 *	stops the closing.
		 **/
		void										CloseOtherTabs();

		/**
		 * Copies the full path of the current file, or only its name, to the clipboard as text (Copy File Path, Copy File Name).
		 *
		 * \param _bNameOnly If true, only the file name (with its extension) is copied.
		 **/
		void										CopyFilePath( bool _bNameOnly = false );

		/**
		 * Runs a Format-menu command on the current tab (Uppercase, Lowercase, Capitalize, Duplicate, Move Lines Up, Move Lines
		 *	Down).
		 *
		 * \param _wId The command.
		 **/
		void										FormatCommand( WORD _wId );

		/**
		 * Shows the menu of a tab when its header is right-clicked.  The right-clicked tab becomes the current tab.
		 *
		 * \param _iTab The index of the tab.
		 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
		 * \return Returns true if a menu was shown.
		 **/
		bool										ShowTabContextMenu( INT _iTab, INT _iX, INT _iY );

		// Performs an Undo.
		void										Undo();

		// Performs a Redo.
		void										Redo();

		// Performs a Cut.
		void										Cut();

		// Performs a Copy As.
		void										Copy( MX_COPY_AS _caFormat = MX_CA_BINARY );

		/**
		 * Performs a Paste from the active clipboard into the current editor.
		 **/
		void										Paste();

		/**
		 * Makes a clipboard the active clipboard for Cut, Copy, and Paste.
		 * 
		 * \param _sIdx The clipboard index (0 is the Windows clipboard).
		 **/
		void										SelectClipboard( size_t _sIdx );

		/**
		 * Empties all clipboards (the Windows clipboard only if it holds this application's data).
		 **/
		void										ClearClipboards();

		// Delete the selection.
		void										DeleteSelectedOrCaret() override;

		// Deletes the character prior to the caret (backspace).
		void										DeletePriorToCaret() override;

		// Select all.
		void										SelectAll();

		// Select word.
		void										SelectWord();

		// Select line.
		void										SelectLine();

		// Reverse the selection.
		void										ReverseSelection();

		// Sets the caret to the beginning of the selection.
		void										MarkSelectionStart();

		// Sets the caret to the end of the selection.
		void										MarkSelectionEnd();

		// Moves the selection back.
		void										MoveSelectionBack();

		// Moves the selection forward.
		void										MoveSelectionForward();

		// Toggle column mode.
		void										ToggleColumnSelection();

		// Enlarge font.
		void										EnlargeFont();

		// Ensmall font.
		void										EnsmallFont();

		// Reset font.
		void										ResetFont();

		// Sets the font size back to normal.
		void										ResetFontSize();

		// Shows the Go To dialog.
		void										ShowGoTo( uint64_t _ui64DefaultAddress = UINT64_MAX );

		/**
		 * Shows the Select Range dialog and selects the range entered.
		 **/
		void										ShowSelectRange();

		/**
		 * Shows the Mini Map Options dialog for the current hex editor.
		 **/
		void										ShowMiniMapOptions();

		/**
		 * Shows the Set Starting Address dialog and sets the address shown for the first byte of the current tab.
		 **/
		void										ShowSetStartingAddress();

		/**
		 * Shows the Find dialog, which searches the current tab while it is open, or the Replace dialog, which also replaces.
		 *
		 * \param _bReplace If true, the Replace dialog is shown.
		 **/
		void										ShowFind( bool _bReplace = false );

		/**
		 * Replaces the selected match of the last search and finds the next or previous one (Find -> Replace Next/Replace Previous).
		 *
		 * \param _bUp Searches backward.
		 **/
		void										ReplaceAgain( bool _bUp );

		/**
		 * Replaces in the current tab with the last search and replacement.  Replace replaces the selection if it is a match and
		 *	selects the next match; Replace All replaces every match.
		 *
		 * \param _faAction MX_FA_REPLACE or MX_FA_REPLACE_ALL.
		 * \param _bUp Replace searches backward.
		 * \param _swsStatus Receives a description of the result.
		 * \return Returns true if something was replaced or a match was selected.
		 **/
		bool										DoReplace( CFindLayout::MX_FIND_ACTION _faAction, bool _bUp, CSecureWString &_swsStatus );

		/**
		 * Shows the Find Strings dialog and finds the strings in the current tab (Find -> Find Strings...).  The strings are shown in
		 *	the Find Results.
		 **/
		void										ShowFindStrings();

		/**
		 * Finds strings in the current tab with the settings in m_fspStringsParms and stores them in the Find Results.
		 *
		 * \param _swsStatus Receives a description of the result.
		 * \return Returns true if the search was done (even if nothing was found).
		 **/
		bool										DoFindStrings( CSecureWString &_swsStatus );

		/**
		 * Repeats the last Go To (Find -> Goto Again).  A relative Go To ("+100" or "-100") moves by the same amount again.
		 **/
		void										GoToAgain();

		/**
		 * Moves the caret to the previous or next sector (multiple of 0x200 bytes, counting the starting address) (Find -> Previous
		 *	Sector/Next Sector).
		 *
		 * \param _bPrev Moves to the previous sector.
		 **/
		void										GoToSector( bool _bPrev );

		/**
		 * Shows the Add/Edit Bookmark dialog (Find -> Add/Edit Bookmark...).  A bookmark at the caret is edited; otherwise a bookmark
		 *	is added at the selection or caret.
		 *
		 * \param _sEdit The index of a bookmark of the current tab to edit, or SIZE_MAX to use the caret.
		 **/
		void										ShowAddBookmark( size_t _sEdit = SIZE_MAX );

		/**
		 * Selects a bookmark in the hex editor and shows its value in the status bar.
		 *
		 * \param _sTab The tab.
		 * \param _sIdx The index of the bookmark.
		 **/
		void										SelectBookmark( size_t _sTab, size_t _sIdx );

		/**
		 * Shows the Bookmarks window (Tools -> Bookmarks), creating it if needed.  A new one is docked on the right, in a tab next to
		 *	the Inspector if the Inspector is docked.  If it is docked behind other dockables, its tab is selected.
		 **/
		void										ShowBookmarks();

		/**
		 * Removes the bookmarks at the caret or adds one at the selection or caret (Find -> Toggle Bookmark).
		 **/
		void										ToggleBookmark();

		/**
		 * Finds the bookmark under the caret of a tab.  The start of the selection is checked first, then the caret (which can be just
		 *	past a selection).
		 *
		 * \param _sTab The tab (the current tab).
		 * \param _ui64Address Receives the address at which the bookmark was found.
		 * \return Returns the index of the bookmark, or SIZE_MAX.
		 **/
		size_t										BookmarkAtCaret( size_t _sTab, uint64_t &_ui64Address );

		/**
		 * Selects the next or previous bookmark of the current tab, wrapping around (Find -> Next Bookmark/Previous Bookmark).
		 *
		 * \param _bPrev Selects the previous bookmark.
		 **/
		void										GoToBookmark( bool _bPrev );

		/**
		 * Removes every bookmark of the current tab (Find -> Clear All Bookmarks).
		 **/
		void										ClearBookmarks();

		/**
		 * Updates the colors and the saved copy of the bookmarks of a tab after they change, and redraws the tab.
		 *
		 * \param _sTab The tab.
		 **/
		void										BookmarksChanged( size_t _sTab );

		/**
		 * Moves the bookmarks of the current tab that follow the caret to the caret.
		 **/
		void										MoveCursorBookmarks();

		/**
		 * Gives the bookmarks of a tab their colors.
		 *
		 * \param _sTab The tab.
		 **/
		void										RefreshBookmarkColors( size_t _sTab );

		/**
		 * Gives the matches in the Find Results their colors in every tab, and redraws the tabs whose colors changed.
		 **/
		void										RefreshFindColors();

		/**
		 * Gets the path under which the bookmarks of a tab are saved.
		 *
		 * \param _sTab The tab.
		 * \return Returns the full path of the file in the tab, or an empty string if the tab is not a file saved on disk.
		 **/
		std::wstring								BookmarkPath( size_t _sTab );

		/**
		 * Finds the tab that shows a data source.
		 *
		 * \param _pheiSource The data source.
		 * \return Returns the index of the tab or SIZE_MAX.
		 **/
		size_t										TabOf( const CHexEditorInterface * _pheiSource ) const;

		/**
		 * Works out where a Go To goes.  An expression that starts with '+' or '-' moves from the caret; any other is an address as
		 *	shown (with the starting address added).
		 *
		 * \param _swsExpression The expression as typed.
		 * \param _rResult The value of the expression.
		 * \param _ui64Target Receives the address to go to.
		 * \param _bRelative Receives true if the Go To is relative to the caret.
		 * \param _i64Delta Receives how far a relative Go To moves.
		 * \param _swsError Receives a description of the problem on failure.
		 * \return Returns true if the address is in the data.
		 **/
		bool										GoToTarget( const CSecureWString &_swsExpression, const ee::CExpEvalContainer::EE_RESULT &_rResult,
			uint64_t &_ui64Target, bool &_bRelative, int64_t &_i64Delta, CSecureWString &_swsError );

		/**
		 * Finds the next or previous match of the last search (Find -> Find Next/Find Previous).  With Quick Find Next/Previous,
		 *	the selected bytes are searched for instead.
		 *
		 * \param _bUp Searches backward.
		 **/
		void										FindAgain( bool _bUp );

		/**
		 * Searches the current tab.  Find Next/Previous selects the match; Find All stores the matches in the Find results.
		 *
		 * \param _fpParms The search.
		 * \param _faAction What to do.
		 * \param _swsStatus Receives a description of the result.
		 * \return Returns true if a match was selected (Find Next/Previous) or if the search was done (Find All, even if nothing
		 *	was found).
		 **/
		bool										DoFind( const CHexFind::MX_FIND_PARMS &_fpParms, CFindLayout::MX_FIND_ACTION _faAction, CSecureWString &_swsStatus );

		/**
		 * Limits a search to the readable parts of a range of a source (process memory), so unallocated memory is skipped.
		 *
		 * \param _heiSource The source.
		 * \param _hfFind The search.
		 * \param _ui64Start The start of the searched range.
		 * \param _ui64End The end of the searched range.
		 **/
		static void									SetFindReadableRanges( const CHexEditorInterface &_heiSource, CHexFind &_hfFind, uint64_t _ui64Start, uint64_t _ui64End );

		/**
		 * Keeps the Hex Editor usable while a long search or replacement runs: after a second messages are handled (with the
		 *	windows disabled) and after 10 seconds a dialog with a Cancel button is shown.  Escape stops the search.
		 **/
		struct MX_FIND_WAIT {
			~MX_FIND_WAIT();


			// == Functions.
			/**
			 * Starts waiting: the wait cursor is shown.
			 *
			 * \param _pwOwner The Hex Editor window.
			 **/
			void									Begin( CWidget * _pwOwner );

			/**
			 * Called as the search progresses.
			 *
			 * \param _dProgress How far the search has gone (0 to 1).
			 * \return Returns false to stop the search.
			 **/
			bool									Progress( double _dProgress );


			// == Members.
			CWidget *								pwOwner = nullptr;							/**< The Hex Editor window. */
			HWND									hOwner = NULL;								/**< Its window. */
			HWND									hActive = NULL;								/**< The window that was active when messages began to be handled. */
			ULONGLONG								ullStart = 0;								/**< When the search started. */
			ULONGLONG								ullLastPump = 0;							/**< When messages were last handled. */
			HCURSOR									hOldCursor = NULL;							/**< The cursor before the search. */
			bool									bCancel = false;							/**< The search is to stop. */
			bool									bPumping = false;							/**< Messages are being handled. */
			std::vector<HWND>						vDisabled;									/**< The windows disabled during the search. */
			CFindLayout::MX_FIND_PROGRESS_PARMS		fppParms;									/**< The parameters of the dialog. */
			CWidget *								pwDialog = nullptr;							/**< The dialog that can stop the search. */
		};

		/**
		 * Gets the results of the Find All searches.
		 *
		 * \return Returns the results.
		 **/
		inline const CFindResults &					FindResults() const { return m_frFindResults; }

		/**
		 * Shows the Hex Editor's Expression Evaluator (Tools -> Expression Evaluator), creating it if needed.  If it is docked
		 *	behind other dockables, its tab is selected.
		 **/
		void										ShowExpEval();

		/**
		 * Shows the Inspector (Tools -> Inspector), creating it if needed.  A new Inspector is docked on the right (if docking is
		 *	allowed).  If it is docked behind other dockables, its tab is selected.
		 **/
		void										ShowInspector();

		/**
		 * Shows the Find Results window (Tools -> Find Results, and after Find All), creating it if needed.  A new one is docked
		 *	along the bottom.  If it is docked behind other dockables, its tab is selected.
		 **/
		void										ShowFindResults();

		/**
		 * Shows the Insert Bytes, Overwrite Bytes, or Set File Size dialog and carries out what was entered.
		 *
		 * \param _ebmMode Which dialog.
		 **/
		void										EditBytes( CEditBytesLayout::MX_EDIT_BYTES_MODE _ebmMode );

		/**
		 * Inserts a file at the caret (Insert File) or writes it over the bytes at the caret (Overwrite File).
		 *
		 * \param _bInsert If true, the file is inserted.
		 **/
		void										InsertOverwriteFile( bool _bInsert );

		/**
		 * Shows the Paste Special dialog and pastes the clipboard format chosen.
		 **/
		void										PasteSpecial();

		/**
		 * Asks for a color and pastes it as text ("#RRGGBB") at the caret (Insert Color).
		 **/
		void										InsertColor();

		/**
		 * Pastes the current date and time as text at the caret (Insert Date/Time).
		 **/
		void										InsertDateTime();

		/**
		 * Gets the results of the Find All searches.
		 *
		 * \return Returns the results.
		 **/
		virtual const CFindResults &				FindResultsList() const override { return m_frFindResults; }

		/**
		 * Removes every result.
		 **/
		virtual void								FindResultsClear() override;

		/**
		 * Shows a result: the tab of its data is made current and the result is selected.
		 *
		 * \param _pheiSource The data that was searched.
		 * \param _ui64Addr The address of the result.
		 * \param _ui64Size The size of the result.
		 **/
		virtual void								FindResultsSelect( const CHexEditorInterface * _pheiSource, uint64_t _ui64Addr, uint64_t _ui64Size ) override;

		/**
		 * Gets the starting address of the view of some data (the number added to the addresses shown).
		 *
		 * \param _pheiSource The data.
		 * \return Returns the starting address, or 0.
		 **/
		virtual uint64_t							FindResultsStartingAddress( const CHexEditorInterface * _pheiSource ) override;

		/**
		 * Gets the data of the current tab.
		 *
		 * \return Returns the data of the current tab, or nullptr.
		 **/
		virtual const CHexEditorInterface *			FindResultsCurrentSource() override;

		/**
		 * Shows a message from the Find Results window in the status bar.
		 *
		 * \param _swsText The message.
		 * \param _bWarning If true, the message is a warning.
		 **/
		virtual void								FindResultsStatus( const CSecureWString &_swsText, bool _bWarning ) override;

		/**
		 * Gets the bookmarks of the current tab.
		 *
		 * \param _pheiSource Receives the data of the current tab (nullptr if no tab is open).
		 * \param _ui64Revision Receives a number that changes whenever any bookmarks change.
		 * \return Returns the bookmarks, or nullptr if no tab is open.
		 **/
		virtual const std::vector<CBookmarks::MX_BOOKMARK> *	BookmarksList( const CHexEditorInterface * &_pheiSource, uint64_t &_ui64Revision ) override;

		/**
		 * Reads the bytes of a bookmark of the current tab (at most enough for the values shown).
		 *
		 * \param _sIdx The index of the bookmark.
		 * \param _vData Receives the bytes.
		 * \return Returns true if any bytes were read.
		 **/
		virtual bool								BookmarksRead( size_t _sIdx, std::vector<uint8_t> &_vData ) override;

		/**
		 * Gets the starting address of the current view (the number added to the addresses shown).
		 *
		 * \return Returns the starting address.
		 **/
		virtual uint64_t							BookmarksStartingAddress() override;

		/**
		 * Gets the color in which bookmarks without custom colors are drawn.
		 *
		 * \return Returns the background color of bookmarks (MX_RGBA()).
		 **/
		virtual COLORREF							BookmarksDefaultColor() override { return m_hecBgColors.crBookmarks; }

		/**
		 * Selects a bookmark of the current tab in the hex editor.
		 *
		 * \param _sIdx The index of the bookmark.
		 **/
		virtual void								BookmarksGoTo( size_t _sIdx ) override { SelectBookmark( CurrentTab(), _sIdx ); }

		/**
		 * Shows the Edit Bookmark dialog for a bookmark of the current tab.
		 *
		 * \param _sIdx The index of the bookmark.
		 **/
		virtual void								BookmarksEdit( size_t _sIdx ) override { ShowAddBookmark( _sIdx ); }

		/**
		 * Removes bookmarks of the current tab.
		 *
		 * \param _vIdx The indices of the bookmarks.
		 **/
		virtual void								BookmarksDelete( const std::vector<size_t> &_vIdx ) override;

		/**
		 * Removes every bookmark of the current tab.
		 **/
		virtual void								BookmarksClear() override { ClearBookmarks(); }

		/**
		 * Gets the data at the inspected address of the current view (the start of the selection, or the caret).
		 *
		 * \param _isSource Receives the data.
		 * \param _sMaxBytes The most bytes to read.
		 * \return Returns false if there is no data to inspect.
		 **/
		virtual bool								InspectorSource( MX_INSPECTOR_SOURCE &_isSource, size_t _sMaxBytes ) override;

		/**
		 * Writes a value typed into the Inspector into the current view, as one Undo step.
		 *
		 * \param _ui64Address The address of the value, relative to the data.
		 * \param _ui64OldSize The number of bytes the value currently uses.
		 * \param _vBytes The new bytes.
		 * \param _bString If true, the value is a string (its size can change in Insert mode).
		 * \param _swsStatus Receives a message for the status bar.
		 * \return Returns true if the value was written.
		 **/
		virtual bool								InspectorWrite( uint64_t _ui64Address, uint64_t _ui64OldSize, const std::vector<uint8_t> &_vBytes,
			bool _bString, CSecureWString &_swsStatus ) override;

		/**
		 * Moves the caret of the current view to an address (Go to Address in the Inspector).
		 *
		 * \param _ui64Address The address, relative to the data.
		 **/
		virtual void								InspectorGoTo( uint64_t _ui64Address ) override;

		/**
		 * Selects the bytes of a value clicked in the Inspector.  The start of the selection (the inspected address) does not change.
		 *
		 * \param _ui64Address The address of the first byte, relative to the data.
		 * \param _ui64Size The number of bytes.
		 **/
		virtual void								InspectorSelect( uint64_t _ui64Address, uint64_t _ui64Size ) override;

		/**
		 * Shows a message from the Inspector in the status bar.
		 *
		 * \param _swsText The message.
		 * \param _bWarning If true, the message is a warning.
		 **/
		virtual void								InspectorStatus( const CSecureWString &_swsText, bool _bWarning ) override;

		/**
		 * Gets the Inspector settings.
		 *
		 * \return Returns the Inspector settings.
		 **/
		virtual CInspector::MX_SETTINGS &			InspectorSettings() override { return m_isInspectorSettings; }

		/**
		 * Informs that a child was removed from a child control (or from this one).  Forgets the Expression Evaluator when it is
		 *	closed.
		 *
		 * \param _pwChild The child that was removed.
		 **/
		virtual void								ChildWasRemoved( const CWidget * _pwChild );

		/**
		 * Reads values for the Expression Evaluator's [address] expressions from the current tab.  Addresses are those shown (they
		 *	include the starting address), and values are read in the byte order of the view.
		 *
		 * \param _ui64Address The address.
		 * \param _ctType The type to read.
		 * \param _uiptrData The CDeusHexMachinaWindow.
		 * \param _peecContainer The expression container.
		 * \param _rResult Receives the value.
		 * \return Returns true if the value was read.
		 **/
		static bool __stdcall						ExpAddressHandler( uint64_t _ui64Address, ee::EE_CAST_TYPES _ctType, uintptr_t _uiptrData,
			ee::CExpEvalContainer * _peecContainer, ee::CExpEvalContainer::EE_RESULT &_rResult );

		/**
		 * Shows the Export Hex dialog and writes the current file, process, or selection to a text file in the format chosen.
		 **/
		void										ExportHex();

		/**
		 * Asks for a file of hex text (or Intel HEX, Motorola, Base64, etc.), converts it to bytes, and opens the bytes as a new file.
		 **/
		void										ImportHex();

		/**
		 * Shows the Change Font dialog and applies the font chosen to the Hex Editor (all tabs share it).
		 **/
		void										ShowChangeFont();

		/**
		 * Shows the Windows Properties dialog of the current file (or of the executable of the current process).
		 **/
		void										ShowProperties();

		/**
		 * Turns Read Only mode on or off for the current tab (not available if the data source itself cannot be written).
		 **/
		void										ToggleReadOnly();

		/**
		 * Turns Keep File Time on or off for the current file.
		 **/
		void										ToggleKeepFileTime();

		/**
		 * Gets the path of the file whose properties are shown for a tab: the file, or the executable of the process.
		 *
		 * \param _sIdx The tab.
		 * \param _pPath Receives the path.
		 * \return Returns true if the tab has such a file.
		 **/
		bool										PropertiesPath( size_t _sIdx, std::filesystem::path &_pPath );

		// Shows the Set Line SPacing dialog.
		void										ShowSetLineSpacing();

		// Shows the Set Custom Line Width dialog.
		void										ShowSetCustomLineWidth();

		// Shows the Set Group Width dialog.
		void										ShowSetGroupWidth();

		// Shows the Set Division Lines dialog.
		void										ShowSetDivisionLines();

		/**
		 * Shows the dialog that sets the address at which division lines start (View -> Division Lines -> Set Starting Division
		 *	Offset).
		 **/
		void										ShowSetDivisionOffset();

		/**
		 * Sets the byte order of the current tab (View -> Endian) and updates everything that shows values.
		 *
		 * \param _bBigEndian If true, the tab becomes big-endian.
		 **/
		void										SetEndian( bool _bBigEndian );

		/**
		 * Changes one of the status-bar formats (View -> Status Bar) and updates the status bar.
		 *
		 * \param _pui32Field The field of the Hex Editor options to change.
		 * \param _ui32Fmt The new format.
		 **/
		void										SetStatusFormat( uint32_t MX_OPTIONS::MX_HEX_EDITOR::* _pui32Field, uint32_t _ui32Fmt );

		/**
		 * Formats a position, size, or selection size for the status bar.
		 *
		 * \param _ui64Value The address or number of bytes.
		 * \param _ui32Fmt The format (an MX_STATUS_FMT value).
		 * \param _bCount If true, _ui64Value is a number of bytes (lines and shorts are rounded up); otherwise it is an address
		 *	(lines are counted from 1).
		 * \param _bCommas If true, decimal numbers have commas between groups of 3 digits.
		 * \param _ui32Bpr The number of bytes per row (for lines).
		 * \return Returns the text.
		 **/
		static CSecureWString						StatusNumber( uint64_t _ui64Value, uint32_t _ui32Fmt, bool _bCount, bool _bCommas, uint32_t _ui32Bpr );

		/**
		 * Appends a number in decimal.
		 *
		 * \param _swsText The text to which to append the number.
		 * \param _ui64Value The number.
		 * \param _bCommas If true, commas are put between groups of 3 digits.
		 **/
		static void									AppendDecimal( CSecureWString &_swsText, uint64_t _ui64Value, bool _bCommas );

		// Sets a status-bar item’s text and "warning" status.
		void										SetStatusBarText( const wchar_t * _pwcText, bool _bWarning = false, size_t _sIdx = 0, bool _bUpdateStore = true ) override;

		// Toggles between Overwrite and Insert.
		void										ToggleOverwriteInsert() override { CHexEditorControlHost::ToggleOverwriteInsert(); UpdateStatusBar_InsertOverwrite(); }

		// Update the status-bar Insert/Overwrite part.
		void										UpdateStatusBar_InsertOverwrite();

		/**
		 * Updates the status-bar Clipboard part to show the active clipboard.
		 **/
		void										UpdateStatusBar_Clipboard();

		// Update the status-bar Little-Endian/Big-Endian part.
		void										UpdateStatusBar_Endian();

		// Update the status-bar Character-Set part.
		void										UpdateStatusBar_CharSet() override;

		// Update the status-bar View Type part.
		void										UpdateStatusBar_ViewType();

		// Update the status-bar Size part.
		void										UpdateStatusBar_Size() override;

		// Updates the status-bar selection ranges/current position/value.
		void										UpdateStatusBar_PosValue_StartSize() override;

		/**
		 * Called when the mouse enters a tab.
		 * 
		 * \param _iIdx The tab the mouse began to hover over.
		 **/
		virtual void								TabMouseEnterTab( INT _iIdx ) override;

		/**
		 * Called when the mouse leaves a tab.
		 * 
		 * \param _iIdx INdex of the tab the mouse left.
		 **/
		virtual void								TabMouseLeftTab( INT _iIdx ) override;

		/**
		 * Gets the widget type identifier.
		 * \brief Returns one of LSW_LT_* constants.
		 *
		 * \return Returns LSW_LT_WIDGET in the base class.
		 */
		virtual uint32_t							WidgetType() const { return MX_DEUS_HEX_MACHINA; }

		// Gets the currently active hex-editor control.
		CHexEditorControl *							CurrentEditor() {
			auto ptTab = Tab();
			if ( !ptTab ) { return nullptr; }
			size_t sIdx = size_t( ptTab->GetCurSel() );
			if ( sIdx >= m_vTabs.size() ) { return nullptr; }
			return m_vTabs[sIdx].phecWidget;
		}

		// Called by the main window before the application closes.
		bool										WillClose();

		/**
		 * Gets the file being edited in a tab.
		 *
		 * \param _sIdx The tab.
		 * \return Returns the file, or nullptr if the tab does not exist or does not edit a file (a process).
		 **/
		CHexEditorFile *							FileAt( size_t _sIdx );

		/**
		 * Gets the file being edited in the current tab.
		 *
		 * \return Returns the file, or nullptr if there is no tab or it does not edit a file (a process).
		 **/
		CHexEditorFile *							CurrentFile();

		/**
		 * Gets the index of the current tab.
		 *
		 * \return Returns the index, or SIZE_MAX if there is no tab.
		 **/
		size_t										CurrentTab();
		
		// Prepares to create the window.  Creates the atom if necessary.
		static void									PrepareWindow();


	protected :
		// == Types.
		/** Data for a tab. */
		struct MX_HEX_TAB {
			CHexEditorControl *						phecWidget = nullptr;
			//CHexEditorInterface *					pheiInterface = nullptr;
			std::shared_ptr<CHexEditorInterface>	pheiInterface;
			/** The colors given to ranges of addresses in the tab (shared with the view). */
			std::shared_ptr<CAddressColors>			spColors;
			/** The bookmarks of the tab. */
			std::vector<CBookmarks::MX_BOOKMARK>	vBookmarks;
			/** The colors of the memory not shown: the emulated memory of a process while its own memory is shown, and the other way around. */
			std::shared_ptr<CAddressColors>			spOtherColors;
			/** The bookmarks of the memory not shown. */
			std::vector<CBookmarks::MX_BOOKMARK>	vOtherBookmarks;
			/** True if the control was last given the process's emulated memory. */
			bool									bEmulatedView = false;
			/** The layout of the emulated memory when the control was last given it. */
			uint64_t								ui64Layout = 0;
		};


		// == Members.
		// The shared options.
		CHexEditorControl::MX_STYLE					m_sOptions[CHexEditorControl::MX_EA_TOTAL];
		// The control foreground colors.
		MX_HEX_EDITOR_COLORS						m_hecFgColors;
		// The control background colors.
		MX_HEX_EDITOR_COLORS						m_hecBgColors;
		// Fixed-width view font.
		CHexEditorControl::MX_FONT_SET				m_fsFixedRowFont;
		// Variable-width view font.
		CHexEditorControl::MX_FONT_SET				m_fsTextViewFont;
		// Image list.
		CImageList									m_iImages;
		// Images.
		CBitmap										m_bBitmaps[MX_I_TOTAL];
		// Image mapping.
		INT											m_iImageMap[MX_I_TOTAL];
		// The hex-editor controls.
		std::vector<MX_HEX_TAB>						m_vTabs;
		// The tast text put into status-bat index 0.
		CSecureWString								m_swsLastStatusText;
		// Whether the last index-0 status-bar text was a warning or not.
		bool										m_bLastStatusTextIsWarning = false;

		// The MHS object where we can access the current process and our options.
		CWindowMemHack *							m_pmhMemHack = nullptr;
		/** The kind of file the toolbar's New button creates: the last one chosen. */
		MX_NEW_FILE									m_nfLastNew = MX_NF_HEX;
		/** The File -> Open Recent submenu (owned by the File menu), or NULL. */
		HMENU										m_hRecentMenu = NULL;
		/** The band shown above the tabs for emulators. */
		CEmulatorBar *								m_pebEmulatorBar = nullptr;
		/** If true, the Select Range dialog last took an end address rather than a size (it starts that way next time). */
		bool										m_bSelectRangeEnd = false;
		/** The Export Hex settings last used (the path is not kept). */
		CExportHexLayout::MX_EXPORT_HEX_PARMS		m_ehpLastExport;
		/** The filter last chosen in Import Hex. */
		DWORD										m_dwLastImportFilter = 1;
		/** The Find settings last used. */
		CHexFind::MX_FIND_PARMS						m_fpFindParms;
		/** What matches were last replaced with. */
		CSecureWString								m_swsReplaceText;
		/** What matches were replaced with (most recent first). */
		std::vector<CSecureWString>					m_vReplaceHistory;
		/** The Find Strings settings last used. */
		CFindStrings::MX_PARMS						m_fspStringsParms;
		/** Was there a Go To (for Goto Again)? */
		bool										m_bHaveGoTo = false;
		/** Was the last Go To relative to the caret? */
		bool										m_bGoToRelative = false;
		/** How far the last relative Go To moved. */
		int64_t										m_i64GoToDelta = 0;
		/** Where the last Go To went (as shown, with the starting address added). */
		uint64_t									m_ui64GoToShown = 0;
		/** What was searched for (most recent first). */
		std::vector<CSecureWString>					m_vFindHistory;
		/** The results of Find All. */
		CFindResults								m_frFindResults;
		/** The data source the Find dialog's locked range belongs to. */
		const CHexEditorInterface *					m_pheiFindLock = nullptr;
		/** Where Incremental Search searches from (the caret when the Find dialog was opened). */
		uint64_t									m_ui64FindAnchor = 0;
		/** The Hex Editor's Expression Evaluator (nullptr until it is shown, and after it is closed). */
		CExpEvalWindow *							m_peeExpEval = nullptr;
		/** The Inspector (nullptr until it is shown, and after it is closed). */
		CInspectorWindow *							m_piInspector = nullptr;
		/** The Inspector settings (kept while the Inspector is closed). */
		CInspector::MX_SETTINGS						m_isInspectorSettings;
		/** The Find Results window (nullptr until it is shown, and after it is closed). */
		CFindResultsWindow *						m_pfrwFindResults = nullptr;
		/** The Bookmarks window (nullptr until it is shown, and after it is closed). */
		CBookmarksWindow *							m_pbwBookmarks = nullptr;
		/** Changes whenever any bookmarks change or a tab is closed (the Bookmarks window watches it). */
		uint64_t									m_ui64BookmarksRevision = 0;
		/** The values last entered into Insert Bytes, Overwrite Bytes, and Set File Size. */
		CEditBytesLayout::MX_EDIT_BYTES_PARMS		m_ebpEditBytes;
		/** Was m_ebpEditBytes entered (rather than the defaults)? */
		bool										m_bEditBytesUsed = false;
		/** Were the positions of the windows stored (when the window began to close, while its floating dockables still existed)? */
		bool										m_bUiCaptured = false;
		/** The clipboard format last pasted with Paste Special. */
		UINT										m_uiPasteSpecialFormat = 0;
		/** The color last inserted with Insert Color. */
		COLORREF									m_crInsertColor = RGB( 0xFF, 0xFF, 0xFF );
		/** The custom colors of Insert Color. */
		COLORREF									m_crCustomColors[16] = {};
		/** The number of untitled files created (for naming them). */
		uint32_t									m_ui32Untitled = 0;

		// The main window class.
		static ATOM									m_aAtom;


		// == Functions.
		/**
		 * The WM_INITMENUPOPUP handler.
		 *
		 * \param _hMenu A handle to the drop-down menu or submenu.
		 * \param _wPos The zero-based relative position of the menu item that opens the drop-down menu or submenu.
		 * \param _bIsWindowMenu Indicates whether the drop-down menu is the window menu. If the menu is the window menu, this parameter is TRUE; otherwise, it is FALSE.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED							InitMenuPopup( HMENU _hMenu, WORD /*_wPos*/, BOOL _bIsWindowMenu );

		/**
		 * Handles TBN_GETINFOTIPW: supplies the tooltips of the toolbar buttons.  The text is decrypted only when it is needed.
		 *
		 * \param _pgitTip The notification data.  iItem is the command ID of the button.
		 * \return Returns LSW_H_HANDLED if text was supplied.
		 */
		virtual LSW_HANDLED							TbnGetInfoTip( LPNMTBGETINFOTIPW _pgitTip ) override;
		
		// Recalc all but the given control.
		void										RecalcAllBut( const CHexEditorControl * _phecSkipMe );

		// Adds a tab.
		bool										AddTab( const std::shared_ptr<CHexEditorInterface> &_spInterface );

		/**
		 * Makes a tab edit a file freshly opened from disk in place of what it edits now (Revert/Refresh, or after saving a read-only
		 *	file under a new name).  The tab is closed if the file cannot be opened.
		 *
		 * \param _sIdx The tab.
		 * \param _pPath The file to open.
		 * \return Returns true if the file was opened.
		 **/
		bool										ReopenTab( size_t _sIdx, const std::filesystem::path &_pPath );

		/**
		 * Updates a tab's text from its data source.
		 *
		 * \param _sIdx The tab.
		 **/
		void										UpdateTabText( size_t _sIdx );

		/**
		 * Gets the process shown by a tab, through which its own memory or its emulated memory is shown.
		 *
		 * \param _sIdx The tab.
		 * \return Returns the process, or nullptr if the tab does not show a process.
		 **/
		CEmulatedProcess *							TabProcess( size_t _sIdx );

		/**
		 * Determines whether a tab shows emulated memory.
		 *
		 * \param _sIdx The tab.
		 * \return Returns true if the tab's process is in emulation mode.
		 **/
		bool										TabIsEmulated( size_t _sIdx );

		/**
		 * Gets the ID of the process shown by a tab.
		 *
		 * \param _sIdx The tab.
		 * \return Returns the process ID, or 0 if the tab does not show a process.
		 **/
		DWORD										TabProcessId( size_t _sIdx );

		/**
		 * Switches a tab between a process's own memory and its emulated memory.  Tabs that show the current process use the setting of all
		 *	of MHS X, so switching one of them switches MHS X.
		 *
		 * \param _sIdx The tab.
		 * \return Returns true if the tab was switched.
		 **/
		bool										ToggleEmulatedMemory( size_t _sIdx );

		/**
		 * Updates the tabs that show a process after its emulation mode, region, or layout changed, and tells MHS X if the process is its own.
		 *
		 * \param _pepProcess The process.
		 * \param _bKeepPosition If true, the caret and scroll position are kept when only the layout changed.
		 **/
		void										ProcessEmulationChanged( CEmulatedProcess * _pepProcess, bool _bKeepPosition );

		/**
		 * Makes a tab show what its process now reads: swaps in the bookmarks and colors of the other memory when the emulation mode changed,
		 *	or reloads the view when the layout of the emulated memory changed.
		 *
		 * \param _sIdx The tab.
		 * \param _bKeepPosition If true, the caret and scroll position are kept when only the layout changed.
		 **/
		void										SyncTabEmulation( size_t _sIdx, bool _bKeepPosition );

		/**
		 * Shows, hides, and updates the emulator band for the current tab.
		 **/
		void										UpdateEmulatorBar();

		/**
		 * Positions the emulator band below the rebar.
		 **/
		void										PlaceEmulatorBar();

		/**
		 * Performs an action of the emulator band.
		 *
		 * \param _ui32Action The action (CEmulatorBar::MX_ACTIONS).
		 * \param _ui64Value The value of the action.
		 * \param _ui64Size The second value of the action.
		 **/
		void										EmulatorAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Makes a tab's control show its emulated memory again after the region or layout changed, discarding what depends on addresses.
		 *
		 * \param _sIdx The tab.
		 * \param _bKeepPosition If true, the caret and scroll position are kept; otherwise the view starts at the top.
		 **/
		void										ReloadEmulatorView( size_t _sIdx, bool _bKeepPosition );

		/**
		 * Enables and disables the toolbar buttons for the current tab (Save, Cut/Copy with a selection, Undo/Redo, etc.)
		 **/
		void										UpdateToolBar();

		/**
		 * Determines whether the current file can be saved under its own name (it is a file, not read-only).
		 *
		 * \return Returns true if Save is available.
		 **/
		bool										CanSave();

		/**
		 * Determines whether any open file can be saved (Save All).
		 *
		 * \return Returns true if at least one file is not read-only.
		 **/
		bool										CanSaveAll();

		/**
		 * Asks for the path of a file to write.
		 *
		 * \param _pwcTitle The title of the dialog.
		 * \param _pSuggested The path (or just the name) to suggest.
		 * \param _bOverwritePrompt If true, asks before an existing file is chosen.
		 * \param _pChosen Receives the chosen path.
		 * \return Returns true if a path was chosen.
		 **/
		bool										AskSavePath( LPCWSTR _pwcTitle, const std::filesystem::path &_pSuggested, bool _bOverwritePrompt, std::filesystem::path &_pChosen );

		/**
		 * Determines whether a path is a file open in any tab (which must not be overwritten except by saving that tab).
		 *
		 * \param _pPath The path.
		 * \param _sSkip A tab to ignore, or SIZE_MAX.
		 * \return Returns true if another tab edits the file.
		 **/
		bool										IsOpenInTab( const std::filesystem::path &_pPath, size_t _sSkip );

		/**
		 * Writes bytes read from a data source to a file (through a temporary file that then replaces it).
		 *
		 * \param _pheiSource The data source.
		 * \param _fGather Gets the ranges to write, a group at a time (filling an empty vector after the last group), in order.  Returns
		 *	false on a memory failure.
		 * \param _pDst The file to write.
		 * \param _dwError Receives the Windows error code on failure.
		 * \return Returns true if the file was written.
		 **/
		static bool									WriteRangesTo( CHexEditorInterface * _pheiSource, const std::function<bool ( std::vector<MX_SEL_RANGE> &, uint64_t )> &_fGather,
			const std::filesystem::path &_pDst, DWORD &_dwError );

		/**
		 * Shows an error about a file.
		 *
		 * \param _swsMsg What failed.
		 * \param _pPath The file.
		 * \param _dwError The Windows error code.
		 **/
		void										FileError( const CSecureWString &_swsMsg, const std::filesystem::path &_pPath, DWORD _dwError );

		// Verification function for the Go To dialog.
		static bool									GoTo_Verify( void * _pvThis, const mx::CNumberInputLayout::MX_NUMBER_DIALOG_PARMS &_ndpParms );

		/**
		 * Checks the address entered in the Set Starting Address dialog.
		 *
		 * \param _pvThis The CDeusHexMachinaWindow.
		 * \param _ndpParms The dialog's parameters, holding the result.
		 * \return Returns true if the result is an unsigned integer.
		 **/
		static bool									StartingAddress_Verify( void * _pvThis, const mx::CNumberInputLayout::MX_NUMBER_DIALOG_PARMS &_ndpParms );

		// Verification of a value fitting into a constant range.
		template <uint64_t _ui64Max = 0xFFFFFFFF>
		static bool									ConstantRange_Verify( void * _pvThis, const mx::CNumberInputLayout::MX_NUMBER_DIALOG_PARMS &_ndpParms ) {
			auto pdhmwThis = static_cast<CDeusHexMachinaWindow *>(_pvThis);
			auto rCastResult = ee::CExpEvalContainer::ConvertResult( _ndpParms.rResult, ee::EE_NC_UNSIGNED );
			if ( rCastResult.ncType != ee::EE_NC_UNSIGNED ) {
				auto swsTitle = _DEC_WS_9607671B_Invalid_Expression;
				auto swsError = _DEC_WS_16D063D0_The_given_expression_must_evaluate_to_an_unsigned_integer_;
				lsw::CBase::MessageBoxError( _ndpParms.pwThis->Wnd(), swsError.c_str(), swsTitle.c_str() );
				return false;
			}
			auto phecControl = pdhmwThis->CurrentEditor();
			if ( !phecControl ) { return true; }	// Internal error but unrecoverable here.
			if constexpr ( _ui64Max != UINT64_MAX ) {
				if ( rCastResult.u.ui64Val > _ui64Max ) {
					auto swsTitle = _DEC_WS_9607671B_Invalid_Expression;
					auto swsError = _DEC_WS_D08434A5_Address_out_of_range_;
					lsw::CBase::MessageBoxError( _ndpParms.pwThis->Wnd(), swsError.c_str(), swsTitle.c_str() );
					return false;
				}
			}
			return true;
		}

	private :
		typedef CDeusHexMachinaLayout				Layout;
	};


}	// namespace mx
