#pragma once

#include "../Disassembler/MXDisasmDocument.h"
#include "../Disassembler/MXDisasmFlowGraph.h"
#include "../MXMhsX.h"
#include "../PE/MXPeControls.h"
#include "../Strings/MXSecureWString.h"

#include <Docking/LSWDockable.h>
#include <LSWWin.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmViewHost
	 * \brief What the views of the Disassembler window ask of the window.
	 **/
	class CDisasmViewHost {
	public :
		virtual ~CDisasmViewHost() {}


		// == Functions.
		/**
		 * Gets the document.
		 *
		 * \return Returns the document.
		 **/
		virtual CDisasmDocument &											DisasmDocument() = 0;

		/**
		 * Shows an address in the listing.
		 *
		 * \param _ui64Address The address.
		 * \param _bRecord If true, the address is added to the navigation history.
		 **/
		virtual void														GoTo( uint64_t _ui64Address, bool _bRecord ) = 0;

		/**
		 * Informs the window that the caret of the listing moved.
		 *
		 * \param _ui64Address The address of the caret.
		 **/
		virtual void														CaretMoved( uint64_t _ui64Address ) = 0;

		/**
		 * Runs a command of the window (a menu item ID).
		 *
		 * \param _wId The command.
		 **/
		virtual void														RunCommand( WORD _wId ) = 0;

		/**
		 * Shows text in the status bar.
		 *
		 * \param _swsText The text.
		 * \param _bWarning If true, the text is a warning.
		 **/
		virtual void														ViewStatus( const CSecureWString &_swsText, bool _bWarning ) = 0;

		/**
		 * Gets the address of the instruction the CPU of the space being viewed is executing (when live): where the instruction starts
		 *	if the emulator says so, otherwise PC (which can be in the middle of an instruction).
		 *
		 * \param _ui64Address Receives the address.
		 * \param _bExact Receives true if the address is known to be the start of the instruction.
		 * \return Returns true if the address is known.
		 **/
		virtual bool														CurrentInstruction( uint64_t &_ui64Address, bool &_bExact ) const = 0;

		/**
		 * Views another space.
		 *
		 * \param _sSpace The index of the space.
		 **/
		virtual void														SpaceChosen( size_t _sSpace ) = 0;

		/**
		 * Selects a bank.
		 *
		 * \param _ui32Bank The bank.
		 **/
		virtual void														BankChosen( uint32_t _ui32Bank ) = 0;

		/**
		 * Goes to an address or symbol typed by the user.
		 *
		 * \param _wsText The text.
		 * \return Returns true if the text named an address.
		 **/
		virtual bool														GoToText( const std::wstring &_wsText ) = 0;

		/**
		 * Changes bytes of the space being viewed (see CDisasmDocument::Patch()) and shows the result.
		 *
		 * \param _ui64Address The first address.
		 * \param _vBytes The new bytes.
		 * \param _swsText What was written, for the list of changes.
		 * \return Returns a CDisasmDocument::MX_PATCH_RESULTS value.
		 **/
		virtual uint32_t													ApplyPatch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText ) = 0;

		/**
		 * Puts back the bytes that changes replaced.
		 *
		 * \param _vIds The IDs of the changes.
		 * \return Returns the number of changes undone.
		 **/
		virtual size_t														RevertPatches( const std::vector<uint32_t> &_vIds ) = 0;

		/**
		 * Sets the label at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsName The label (empty to remove).
		 **/
		virtual void														LabelEdited( uint64_t _ui64Address, const CSecureWString &_swsName ) = 0;

		/**
		 * Sets the comment at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsText The comment (empty to remove).
		 **/
		virtual void														CommentEdited( uint64_t _ui64Address, const CSecureWString &_swsText ) = 0;

		/**
		 * Gives the keyboard focus back to the listing.
		 **/
		virtual void														FocusListing() = 0;

		/**
		 * Shows an address of any space, selecting a bank first if needed, and adds the place being left to the navigation history.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank to select, or CDisasmSource::MX_SV_NO_BANK to keep the selected bank.
		 * \param _ui64Address The address.
		 **/
		virtual void														NavigateTo( size_t _sSpace, uint32_t _ui32Bank, uint64_t _ui64Address ) = 0;

		/**
		 * Highlights every use of a word (a register, a name, a number, or a mnemonic) in the views, or stops highlighting.
		 *
		 * \param _wsWord The word (empty to stop highlighting).
		 * \param _ui8Kind The MX_DIS_TOKEN_KIND of the word (registers match every register they are part of or that is part of them).
		 **/
		virtual void														SetHighlight( const std::wstring &_wsWord, uint8_t _ui8Kind ) = 0;

		/**
		 * Gets the highlighted word.
		 *
		 * \return Returns the word, or an empty string.
		 **/
		virtual const std::wstring &										HighlightWord() const = 0;

		/**
		 * Determines whether a word is a use of the highlighted word.
		 *
		 * \param _wsText The word.
		 * \param _ui8Kind The MX_DIS_TOKEN_KIND of the word.
		 * \return Returns true if the word should be highlighted.
		 **/
		virtual bool														HighlightMatches( const std::wstring &_wsText, uint8_t _ui8Kind ) const = 0;

		/**
		 * Gets what the listing shows.
		 *
		 * \param _ui64First Receives the address of the first visible line.
		 * \param _ui64Last Receives the last address of the last visible line.
		 * \param _ui64Caret Receives the address of the caret.
		 * \return Returns true if the listing shows lines.
		 **/
		virtual bool														ListingView( uint64_t &_ui64First, uint64_t &_ui64Last, uint64_t &_ui64Caret ) const = 0;

		/**
		 * Informs the window that the listing scrolled.
		 **/
		virtual void														ListingScrolled() = 0;
	};


	/**
	 * Class CDisasmDock
	 * \brief A dockable pane of the Disassembler window that hosts one panel.
	 **/
	class CDisasmDock : public lsw::CDockable {
	public :
		CDisasmDock( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * Sets the panel shown in the pane (a child of the pane).
		 *
		 * \param _pwContent The panel.
		 **/
		void																SetContent( CWidget * _pwContent );

		/**
		 * Gets the panel shown in the pane.
		 *
		 * \return Returns the panel.
		 **/
		CWidget *															Content() const { return m_pwContent; }

		/**
		 * Sets the size the pane prefers when docked.
		 *
		 * \param _iWidth The width.
		 * \param _iHeight The height.
		 **/
		void																SetPreferredSize( INT _iWidth, INT _iHeight ) {
			m_iPrefW = _iWidth;
			m_iPrefH = _iHeight;
		}

		/**
		 * Gets the width the pane prefers when docked.
		 *
		 * \return Returns the width.
		 **/
		virtual INT															PreferredDockWidth() override { return m_iPrefW; }

		/**
		 * Gets the height the pane prefers when docked.
		 *
		 * \return Returns the height.
		 **/
		virtual INT															PreferredDockHeight() override { return m_iPrefH; }

		/**
		 * Handles WM_SIZE.  Fills the pane with the panel.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles WM_WINDOWPOSCHANGED.  Keeps the panel filling the pane even when the pane is docked or floated without a WM_SIZE.
		 *
		 * \param _pwpPos The new position.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													WindowPosChanged( const WINDOWPOS * _pwpPos ) override;

		/**
		 * Informs the pane that a child was removed.
		 *
		 * \param _pwChild The child.
		 **/
		virtual void														ChildWasRemoved( const CWidget * _pwChild ) override;

		/**
		 * Places the panel.
		 **/
		void																PlaceContent();


	protected :
		// == Members.
		/** The panel. */
		CWidget *															m_pwContent = nullptr;
		/** The preferred width. */
		INT																	m_iPrefW = 300;
		/** The preferred height. */
		INT																	m_iPrefH = 220;
	};


	/**
	 * Class CDisasmPanel
	 * \brief The base of the panels of the Disassembler window: a host, shared colors, and rows of labels and values.
	 **/
	class CDisasmPanel : public CPeControl {
	public :
		CDisasmPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A colored run of text. */
		struct MX_RUN {
			std::wstring													wsText;													/**< The text. */
			COLORREF														crColor = 0;											/**< The color. */
			COLORREF														crBack = CLR_INVALID;									/**< The background (CLR_INVALID for none). */
			uint8_t															ui8Kind = MX_DTK_TEXT;									/**< The MX_DIS_TOKEN_KIND of the text (for highlighting). */
		};

		/** A row of a key/value list. */
		struct MX_ROW {
			CSecureWString													swsLabel;												/**< The label (empty for a heading row). */
			std::vector<MX_RUN>												vValue;													/**< The value. */
			CSecureWString													swsHeading;												/**< The heading (if swsLabel is empty). */
			bool															bMono = true;											/**< True to draw the value in the monospaced font. */
			bool															bWide = false;											/**< True to draw the value across the whole width, without a label. */
		};


		// == Functions.
		/**
		 * Sets the host.
		 *
		 * \param _pdvhHost The host.
		 **/
		void																SetHost( CDisasmViewHost * _pdvhHost ) { m_pdvhHost = _pdvhHost; }

		/**
		 * Gets the color of a token.
		 *
		 * \param _ui8Kind The MX_DIS_TOKEN_KIND.
		 * \return Returns the color.
		 **/
		static COLORREF														TokenColor( uint8_t _ui8Kind );

		/**
		 * Gets the color of a mnemonic.
		 *
		 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
		 * \param _bUndocumented True for undocumented opcodes.
		 * \return Returns the color.
		 **/
		static COLORREF														MnemonicColor( uint8_t _ui8Highlight, bool _bUndocumented );

		/**
		 * Gets the color of user comments.
		 *
		 * \return Returns the color.
		 **/
		static COLORREF														CommentColor() { return RGB( 0x3B, 0x7D, 0x23 ); }

		/**
		 * Gets the color of labels.
		 *
		 * \return Returns the color.
		 **/
		static COLORREF														LabelColor() { return RGB( 0x00, 0x5A, 0x9E ); }

		/**
		 * Makes a run of text.
		 *
		 * \param _wsText The text.
		 * \param _crColor The color.
		 * \return Returns the run.
		 **/
		static MX_RUN														Run( const std::wstring &_wsText, COLORREF _crColor ) {
			MX_RUN rRun;
			rRun.wsText = _wsText;
			rRun.crColor = _crColor;
			return rRun;
		}

		/**
		 * Makes runs from the text and tokens of an instruction.
		 *
		 * \param _ltText The text of a line.
		 * \param _vRuns Receives the runs.
		 **/
		static void															LineRuns( const CDisasmDocument::MX_LINE_TEXT &_ltText, std::vector<MX_RUN> &_vRuns );


	protected :
		// == Members.
		/** The host. */
		CDisasmViewHost *													m_pdvhHost = nullptr;
		/** The rows. */
		std::vector<MX_ROW>													m_vRows;


		// == Functions.
		/**
		 * Draws rows.
		 *
		 * \param _hDc The device context.
		 * \param _iX The left of the rows.
		 * \param _iY The top of the first row.
		 * \param _iWidth The width of the rows.
		 * \param _iLabelW The width of the labels.
		 * \return Returns the bottom of the last row.
		 **/
		int																	DrawRows( HDC _hDc, int _iX, int _iY, int _iWidth, int _iLabelW ) const;

		/**
		 * Gets the height of the rows.
		 *
		 * \return Returns the height.
		 **/
		int																	RowsHeight() const;

		/**
		 * Gets the height of a row.
		 *
		 * \param _rRow The row.
		 * \return Returns the height.
		 **/
		static int															RowHeight( const MX_ROW &_rRow );

		/**
		 * Draws runs of text.
		 *
		 * \param _hDc The device context.
		 * \param _vRuns The runs.
		 * \param _iX The left.
		 * \param _iY The top.
		 * \param _iH The height of the line.
		 * \param _iMaxX The right edge.
		 * \param _fFont The font.
		 * \param _pdvhMark If not nullptr, runs that are uses of the word the host highlights are marked.
		 * \return Returns the right of the text.
		 **/
		static int															DrawRuns( HDC _hDc, const std::vector<MX_RUN> &_vRuns, int _iX, int _iY, int _iH, int _iMaxX, MX_FONTS _fFont, const CDisasmViewHost * _pdvhMark = nullptr );

		/**
		 * Gets the color behind highlighted words.
		 *
		 * \return Returns the color.
		 **/
		static COLORREF														HighlightColor() { return RGB( 0xFF, 0xEC, 0x8C ); }

		/**
		 * Creates a native child control.
		 *
		 * \param _wType The LSW_LAYOUTTYPES of the control.
		 * \param _wId The ID.
		 * \param _dwStyle The style.
		 * \param _dwStyleEx The extended style.
		 * \return Returns the control, or nullptr.
		 **/
		CWidget *															Native( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx );

		/**
		 * Gets the text of a native control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static CSecureWString												ControlText( const CWidget * _pwControl );
	};


	/**
	 * Class CDisasmContextBar
	 * \brief The band below the toolbar: the CPU, the address space, the bank, the Go To box, and Live Sync.
	 **/
	class CDisasmContextBar : public CDisasmPanel {
	public :
		CDisasmContextBar( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );
		~CDisasmContextBar();


		// == Enumerations.
		/** Child IDs. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_SPACE														= 100,					/**< The address space list. */
			MX_CI_BANK,																				/**< The bank list. */
			MX_CI_GOTO,																				/**< The Go To box. */
			MX_CI_LIVE,																				/**< The Live Sync check box. */
			MX_CI_FOLLOW,																			/**< The Follow PC check box. */
		};


		// == Functions.
		/**
		 * Updates the controls from the document.
		 *
		 * \param _bLive True if Live Sync is on.
		 * \param _bFollow True if Follow PC is on.
		 **/
		void																Update( bool _bLive, bool _bFollow );

		/**
		 * Gives the keyboard focus to the Go To box and selects its text.
		 **/
		void																FocusGoTo();

		/**
		 * Gets the height of the band.
		 *
		 * \return Returns the height.
		 **/
		static int															PreferredHeight();


	protected :
		// == Members.
		/** The space list. */
		CWidget *															m_pwSpace = nullptr;
		/** The bank list. */
		CWidget *															m_pwBank = nullptr;
		/** The Go To box. */
		CWidget *															m_pwGoTo = nullptr;
		/** The Live Sync check box. */
		CWidget *															m_pwLive = nullptr;
		/** The Follow PC check box. */
		CWidget *															m_pwFollow = nullptr;
		/** The CPU name. */
		CSecureWString														m_swsCpu;
		/** Labels drawn by the band. */
		CSecureWString														m_swsLabels[3];
		/** True while the controls are being filled. */
		bool																m_bUpdating = false;
		/** The space list as filled (to avoid refilling). */
		std::vector<CSecureWString>											m_vSpaceNames;
		/** The bank count and selection as filled. */
		uint32_t															m_ui32Banks = 0;
		/** The positions of the labels. */
		int																	m_iLabelX[3] = {};


		// == Functions.
		/**
		 * Places the controls.
		 **/
		void																LayOut();

		/**
		 * Selects an item of a combo box if it is not already selected.
		 *
		 * \param _pwCombo The combo box.
		 * \param _iSel The item to select (-1 for none).
		 **/
		static void															SelectItem( CWidget * _pwCombo, int _iSel );

		/**
		 * Enables or disables a control if its state differs.
		 *
		 * \param _pwControl The control.
		 * \param _bEnable True to enable the control.
		 **/
		static void															EnableControl( CWidget * _pwControl, bool _bEnable );

		/**
		 * Checks or unchecks a check box if its state differs.
		 *
		 * \param _pwControl The check box.
		 * \param _bCheck True to check the box.
		 **/
		static void															CheckControl( CWidget * _pwControl, bool _bCheck );

		/**
		 * Draws the band.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void														Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Gets the background color.
		 *
		 * \return Returns the color of panels.
		 **/
		virtual COLORREF													BackColor() const override { return Colors().crPanel; }

		/**
		 * Handles WM_SIZE.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles WM_COMMAND from the controls.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The ID of the control.
		 * \param _pwSrc The control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles keys typed into the Go To box.
		 *
		 * \param _hWnd The window.
		 * \param _uMsg The message.
		 * \param _wParam The first parameter.
		 * \param _lParam The second parameter.
		 * \param _uIdSubclass The subclass ID.
		 * \param _dwRefData The CDisasmContextBar.
		 * \return Returns the result of the message.
		 **/
		static LRESULT CALLBACK												GoToProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData );
	};


	/**
	 * Class CDisasmWorkspacePanel
	 * \brief The Workspace pane: the source, its address spaces, entry points, functions, and labels.
	 **/
	class CDisasmWorkspacePanel : public CDisasmPanel {
	public :
		CDisasmWorkspacePanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );
		~CDisasmWorkspacePanel();


		// == Enumerations.
		/** Child IDs. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_FILTER													= 100,					/**< The filter box. */
		};

		/** Sections. */
		enum MX_SECTIONS : uint8_t {
			MX_S_SPACES,																				/**< The address spaces. */
			MX_S_ENTRIES,																			/**< The entry points. */
			MX_S_FUNCTIONS,																			/**< The functions. */
			MX_S_LABELS,																				/**< The user labels. */
			MX_S_TOTAL																				/**< The number of sections. */
		};


		// == Functions.
		/**
		 * Sets the description of the source.
		 *
		 * \param _swsTitle The name of the source.
		 * \param _swsDetails The details.
		 **/
		void																SetSourceInfo( const CSecureWString &_swsTitle, const CSecureWString &_swsDetails );

		/**
		 * Rebuilds the rows if the document changed.
		 *
		 * \param _bForce If true, the rows are rebuilt even if the document did not change.
		 **/
		void																Update( bool _bForce );

		/**
		 * Marks the function that holds the caret.
		 *
		 * \param _ui64Address The address of the caret.
		 **/
		void																SetCaret( uint64_t _ui64Address );


	protected :
		// == Types.
		/** A row. */
		struct MX_ITEM {
			CSecureWString													swsText;												/**< The text. */
			std::wstring													wsRight;												/**< The text on the right (an address). */
			uint64_t														ui64Value = 0;											/**< The address (or the space for spaces). */
			uint8_t															ui8Section = MX_S_TOTAL;								/**< The section (MX_S_TOTAL for headers). */
			uint8_t															ui8HeaderOf = MX_S_TOTAL;								/**< The section of a header. */
			bool															bCurrent = false;										/**< True for the current space or function. */
		};


		// == Members.
		/** The filter box. */
		CWidget *															m_pwFilter = nullptr;
		/** The items shown. */
		std::vector<MX_ITEM>												m_vItems;
		/** The revision of the document the items were made from. */
		uint64_t															m_ui64Revision = 0;
		/** The source title. */
		CSecureWString														m_swsTitle;
		/** The source details. */
		CSecureWString														m_swsDetails;
		/** The section names. */
		CSecureWString														m_swsSections[MX_S_TOTAL];
		/** The empty-state text. */
		CSecureWString														m_swsEmpty;
		/** True for collapsed sections. */
		bool																m_bCollapsed[MX_S_TOTAL] = {};
		/** The first visible item. */
		size_t																m_sTop = 0;
		/** The item under the mouse. */
		size_t																m_sHot = SIZE_MAX;
		/** The selected item. */
		size_t																m_sSel = SIZE_MAX;
		/** The function that holds the caret. */
		uint64_t															m_ui64CaretFunc = UINT64_MAX;


		// == Functions.
		/**
		 * Rebuilds the items.
		 **/
		void																Rebuild();

		/**
		 * Gets the top of the list.
		 *
		 * \return Returns the top of the list in client coordinates.
		 **/
		int																	ListTop() const;

		/**
		 * Gets the height of an item.
		 *
		 * \return Returns the height.
		 **/
		static int															ItemHeight();

		/**
		 * Gets the item at a point.
		 *
		 * \param _iY The vertical position.
		 * \return Returns the index of the item, or SIZE_MAX.
		 **/
		size_t																ItemAt( int _iY ) const;

		/**
		 * Activates an item.
		 *
		 * \param _sIdx The index of the item.
		 **/
		void																ActivateItem( size_t _sIdx );

		/**
		 * Updates the scroll bar.
		 **/
		void																UpdateScroll();

		/**
		 * Scrolls.
		 *
		 * \param _sTop The new first visible item.
		 **/
		void																ScrollTo( size_t _sTop );

		/**
		 * Draws the panel.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void														Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Gets the background color.
		 *
		 * \return Returns the color of panels.
		 **/
		virtual COLORREF													BackColor() const override { return Colors().crPanel; }

		/**
		 * Handles WM_SIZE.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles WM_COMMAND from the filter box.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The ID of the control.
		 * \param _pwSrc The control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles WM_VSCROLL.
		 *
		 * \param _uScrollPos The position.
		 * \param _uScrollType The request.
		 * \param _pwWidget The scroll bar control, or nullptr.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													VScroll( USHORT _uScrollPos, USHORT _uScrollType, CWidget * _pwWidget ) override;

		/**
		 * Handles WM_MOUSEWHEEL.
		 *
		 * \param _dwVirtKeys The keys and the wheel delta.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONDOWN.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSEMOVE.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSELEAVE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseLeave() override;

		/**
		 * Handles WM_KEYDOWN.
		 *
		 * \param _uiKeyCode The key.
		 * \param _uiFlags The flags.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * Gets the keys the panel handles.
		 *
		 * \param _wKey The key.
		 * \return Returns DLGC_WANTARROWS.
		 **/
		virtual WORD														GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};


	/**
	 * Class CDisasmInspectorPanel
	 * \brief The Instruction Inspector pane: everything known about the item at the caret, with its label and comment.
	 **/
	class CDisasmInspectorPanel : public CDisasmPanel {
	public :
		CDisasmInspectorPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );
		~CDisasmInspectorPanel();


		// == Enumerations.
		/** Child IDs. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_LABEL														= 100,					/**< The label box. */
			MX_CI_COMMENT,																			/**< The comment box. */
		};


		// == Functions.
		/**
		 * Shows the item at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _bValid False if there is nothing to show.
		 **/
		void																Inspect( uint64_t _ui64Address, bool _bValid );

		/**
		 * Gives the keyboard focus to the label box.
		 **/
		void																FocusLabel();

		/**
		 * Gives the keyboard focus to the comment box.
		 **/
		void																FocusComment();


	protected :
		// == Enumerations.
		/** Limits. */
		enum MX_LIMITS : size_t {
			MX_L_LS_LINES													= 48,					/**< The most lines of LS-code shown. */
			MX_L_KNOWN														= 16,					/**< The most registers with known values shown. */
		};


		// == Members.
		/** The label box. */
		CWidget *															m_pwLabel = nullptr;
		/** The comment box. */
		CWidget *															m_pwComment = nullptr;
		/** The address shown. */
		uint64_t															m_ui64Address = 0;
		/** True if an address is shown. */
		bool																m_bValid = false;
		/** The instruction (the title). */
		std::vector<MX_RUN>													m_vTitle;
		/** Chips under the title. */
		std::vector<std::pair<CSecureWString, COLORREF>>					m_vChips;
		/** Labels of the edit boxes. */
		CSecureWString														m_swsEditLabels[2];
		/** The empty-state text. */
		CSecureWString														m_swsEmpty;
		/** The vertical position of the edit boxes. */
		int																	m_iEditsY = 0;


		// == Functions.
		/**
		 * Places the edit boxes.
		 **/
		void																LayOut();

		/**
		 * Applies the text of an edit box.
		 *
		 * \param _wId The ID of the box.
		 **/
		void																Apply( WORD _wId );

		/**
		 * Colors a line of LS-code.
		 *
		 * \param _wsLine The line.
		 * \return Returns the runs.
		 **/
		static std::vector<MX_RUN>											LsRuns( const std::wstring &_wsLine );

		/**
		 * Draws the panel.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void														Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called when the panel scrolls.
		 **/
		virtual void														Scrolled() override { LayOut(); }

		/**
		 * Handles WM_SIZE.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles keys typed into the edit boxes.
		 *
		 * \param _hWnd The window.
		 * \param _uMsg The message.
		 * \param _wParam The first parameter.
		 * \param _lParam The second parameter.
		 * \param _uIdSubclass The subclass ID.
		 * \param _dwRefData The CDisasmInspectorPanel.
		 * \return Returns the result of the message.
		 **/
		static LRESULT CALLBACK												EditProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData );
	};


	/**
	 * Class CDisasmRegistersPanel
	 * \brief The Registers pane: the registers and flags of the emulated CPU.
	 **/
	class CDisasmRegistersPanel : public CDisasmPanel {
	public :
		CDisasmRegistersPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );


		// == Functions.
		/**
		 * Shows registers.
		 *
		 * \param _cCpu The registers.
		 * \param _bAvailable True if the source can supply registers.
		 **/
		void																SetCpu( const CDisasmDocument::MX_CPU &_cCpu, bool _bAvailable );


	protected :
		// == Members.
		/** The registers. */
		CDisasmDocument::MX_CPU												m_cCpu;
		/** The previous registers (changed values are highlighted). */
		CDisasmDocument::MX_CPU												m_cPrev;
		/** True if registers can be read. */
		bool																m_bAvailable = false;
		/** The empty-state text. */
		CSecureWString														m_swsEmpty;
		/** The heading of the flags. */
		CSecureWString														m_swsFlags;
		/** The heading of the current instruction. */
		CSecureWString														m_swsInstruction;
		/** The label of the address of the current instruction. */
		CSecureWString														m_swsStartsAt;
		/** The word before the cycle number. */
		CSecureWString														m_swsCycle;
		/** The text shown when the emulator does not say where the current instruction starts. */
		CSecureWString														m_swsNoInstruction;
		/** The names of the CDisasmSource::MX_INSTRUCTION_FLAGS bits, in bit order. */
		CSecureWString														m_swsStates[5];


		// == Functions.
		/**
		 * Draws the panel.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void														Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Handles WM_LBUTTONDBLCLK (going to an address held in a register).
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDblClk( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;
	};


	/**
	 * Class CDisasmXrefPanel
	 * \brief The Cross References pane: everything that refers to the item at the caret.
	 **/
	class CDisasmXrefPanel : public CDisasmPanel {
	public :
		CDisasmXrefPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );


		// == Functions.
		/**
		 * Shows the references to an address.
		 *
		 * \param _ui64Address The address.
		 * \param _bValid False if there is nothing to show.
		 **/
		void																ShowReferencesTo( uint64_t _ui64Address, bool _bValid );

		/**
		 * Gets the number of references shown.
		 *
		 * \return Returns the number of references.
		 **/
		size_t																Count() const { return m_vRefs.size(); }


	protected :
		// == Types.
		/** A row. */
		struct MX_REF {
			uint64_t														ui64From = 0;											/**< The address of the reference. */
			std::wstring													wsFrom;													/**< The name of the address. */
			std::wstring													wsKind;													/**< The kind. */
			std::vector<MX_RUN>												vInstr;													/**< The instruction. */
			std::wstring													wsWhere;												/**< The function. */
			bool															bUp = false;											/**< True if the reference is above the target. */
		};


		// == Members.
		/** The references. */
		std::vector<MX_REF>													m_vRefs;
		/** The heading. */
		CSecureWString														m_swsHeading;
		/** The column names. */
		CSecureWString														m_swsColumns[4];
		/** The empty-state text. */
		CSecureWString														m_swsEmpty;
		/** The first visible row. */
		size_t																m_sTop = 0;
		/** The selected row. */
		size_t																m_sSel = SIZE_MAX;
		/** The row under the mouse. */
		size_t																m_sHot = SIZE_MAX;
		/** The address whose references are shown. */
		uint64_t															m_ui64Shown = 0;
		/** True if references are shown. */
		bool																m_bShown = false;


		// == Functions.
		/**
		 * Gets the height of a row.
		 *
		 * \return Returns the height.
		 **/
		static int															RowHeight();

		/**
		 * Gets the top of the list.
		 *
		 * \return Returns the top.
		 **/
		static int															ListTop();

		/**
		 * Gets the row at a point.
		 *
		 * \param _iY The vertical position.
		 * \return Returns the index of the row, or SIZE_MAX.
		 **/
		size_t																RowAt( int _iY ) const;

		/**
		 * Updates the scroll bar.
		 **/
		void																UpdateScroll();

		/**
		 * Draws the panel.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void														Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Handles WM_SIZE.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles WM_VSCROLL.
		 *
		 * \param _uScrollPos The position.
		 * \param _uScrollType The request.
		 * \param _pwWidget The scroll bar control, or nullptr.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													VScroll( USHORT _uScrollPos, USHORT _uScrollType, CWidget * _pwWidget ) override;

		/**
		 * Handles WM_MOUSEWHEEL.
		 *
		 * \param _dwVirtKeys The keys and the wheel delta.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONDOWN.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONDBLCLK.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDblClk( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSEMOVE.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSELEAVE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseLeave() override;

		/**
		 * Handles WM_KEYDOWN.
		 *
		 * \param _uiKeyCode The key.
		 * \param _uiFlags The flags.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * Gets the keys the panel handles.
		 *
		 * \param _wKey The key.
		 * \return Returns DLGC_WANTARROWS.
		 **/
		virtual WORD														GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};


	/**
	 * Class CDisasmFlowPanel
	 * \brief The Control Flow and Call Graph panes: the basic blocks of the function that holds the caret, drawn as a graph whose
	 *	edges show the conditions that choose them, or the callers and callees of that function.  Blocks (or functions) can be
	 *	grouped, and groups collapsed into one block; a minimap shows the whole graph when it does not fit.
	 **/
	class CDisasmFlowPanel : public CDisasmPanel {
	public :
		CDisasmFlowPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );
		~CDisasmFlowPanel();


		// == Enumerations.
		/** Timers. */
		enum MX_TIMERS : UINT_PTR {
			MX_T_REBUILD													= 0x4D46,				/**< A rebuild that was put off while the document changes quickly. */
		};

		/** What the pane draws. */
		enum MX_FLOW_MODES : uint8_t {
			MX_FM_FLOW,																				/**< The control flow of the function. */
			MX_FM_CALLS,																			/**< The callers and callees of the function. */
		};

		/** Commands of the context menu. */
		enum MX_FLOW_COMMANDS : UINT {
			MX_FC_GROUP														= 1,					/**< Group the selected blocks (G). */
			MX_FC_UNGROUP,																			/**< Remove the group under the mouse. */
			MX_FC_COLLAPSE,																			/**< Collapse the group under the mouse. */
			MX_FC_EXPAND,																			/**< Expand the group under the mouse. */
			MX_FC_COLLAPSE_ALL,																		/**< Collapse every group. */
			MX_FC_EXPAND_ALL,																		/**< Expand every group. */
			MX_FC_MINIMAP,																			/**< Show or hide the minimap. */
			MX_FC_FIT,																				/**< Fit the graph in the pane. */
			MX_FC_ACTUAL,																			/**< Draw the graph at 100%. */
			MX_FC_OUTSIDE,																			/**< Show or hide calls to imports and other code. */
			MX_FC_GO,																				/**< Go to the block or function under the mouse. */
			MX_FC_CALLERS													= 20,					/**< Show 0 to 4 levels of callers (MX_FC_CALLERS + levels). */
			MX_FC_CALLEES													= 30,					/**< Show 1 to 4 levels of callees (MX_FC_CALLEES + levels). */
		};

		/** Limits. */
		enum MX_FLOW_PANEL_LIMITS : uint32_t {
			MX_FPL_MAX_ROWS													= 160,					/**< The most instructions drawn in one block. */
			MX_FPL_MAX_MNEMONIC												= 10,					/**< The widest mnemonic column, in characters. */
			MX_FPL_SLOW_BUILD												= 40,					/**< A build that takes at least this many milliseconds is not repeated more often than MX_FPL_REBUILD_DELAY. */
			MX_FPL_REBUILD_DELAY											= 1000,					/**< The least time between slow rebuilds caused by changing bytes, in milliseconds. */
		};


		// == Functions.
		/**
		 * Shows the graph of the function that holds the caret, and marks the instruction at the caret.
		 *
		 * \param _ui64Address The address of the caret.
		 * \param _bValid False if there is no caret.
		 **/
		void																ShowCaret( uint64_t _ui64Address, bool _bValid );

		/**
		 * Rebuilds the graph (after options that change the text of instructions change).
		 **/
		void																Refresh();

		/**
		 * Sets what the pane draws.
		 *
		 * \param _ui8Mode The MX_FLOW_MODES value.
		 **/
		void																SetMode( uint8_t _ui8Mode );

		/**
		 * Gets what the pane draws.
		 *
		 * \return Returns an MX_FLOW_MODES value.
		 **/
		uint8_t																Mode() const { return m_ui8Mode; }


	protected :
		// == Types.
		/** The text of a block. */
		struct MX_BLOCK_TEXT {
			std::wstring													wsAddress;												/**< The address. */
			std::wstring													wsName;													/**< The name of the address. */
			std::vector<std::vector<MX_RUN>>								vRows;													/**< The instructions drawn. */
			std::vector<uint64_t>											vAddresses;												/**< The address of each row. */
			size_t															sHidden = 0;											/**< Instructions left out. */
			std::wstring													wsNote;													/**< A note drawn at the bottom (if there is no note about how the block ends). */
			std::wstring													wsTag;													/**< The title of the expanded group the block is in. */
			uint32_t														ui32Group = UINT32_MAX;									/**< The group the block stands for or is in, or UINT32_MAX. */
			bool															bCollapsed = false;										/**< True if the block is a collapsed group. */
		};

		/** A group of blocks (or functions), remembered by the addresses of its members so that it survives rebuilding the graph. */
		struct MX_GROUP_STATE {
			std::vector<uint64_t>											vMembers;												/**< The addresses of the members. */
			std::wstring													wsTitle;												/**< The title. */
			bool															bCollapsed = true;										/**< True if the group is drawn as one block. */
		};


		// == Members.
		/** The graph drawn (with collapsed groups as single blocks). */
		CDisasmFlowGraph													m_dfgGraph;
		/** The whole graph. */
		CDisasmFlowGraph													m_dfgFull;
		/** What the pane draws (MX_FLOW_MODES). */
		uint8_t																m_ui8Mode = MX_FM_FLOW;
		/** For each block of m_dfgFull, the block of m_dfgGraph drawn for it. */
		std::vector<uint32_t>												m_vShownAs;
		/** The groups of each graph (by the address of the function; call graphs share the key UINT64_MAX). */
		std::map<uint64_t, std::vector<MX_GROUP_STATE>>						m_mGroups;
		/** For each block of m_dfgGraph, nonzero if it is selected. */
		std::vector<uint8_t>												m_vSelected;
		/** What the call graph shows. */
		CDisasmCallGraph::MX_OPTIONS										m_oCalls;
		/** For each block of m_dfgFull (call graphs), the node of the call graph. */
		std::vector<uint32_t>												m_vCallNodes;
		/** True to show the minimap when the graph does not fit. */
		bool																m_bMinimap = true;
		/** True while the minimap is being dragged. */
		bool																m_bMinimapDrag = false;
		/** Words of call graphs (functions, calls, callers, more calls not shown, group of, blocks, functions, instructions). */
		CSecureWString														m_swsCallWords[10];
		/** The text of each block. */
		std::vector<MX_BLOCK_TEXT>											m_vText;
		/** The result of the last build (CDisasmFlowGraph::MX_BUILD_RESULTS). */
		uint8_t																m_ui8Result = CDisasmFlowGraph::MX_BR_NO_FUNCTION;
		/** True if a graph has been built. */
		bool																m_bBuilt = false;
		/** The revision of the document the graph was built from. */
		uint64_t															m_ui64Revision = 0;
		/** The entry of the function shown. */
		uint64_t															m_ui64Function = 0;
		/** The name of the function shown. */
		std::wstring														m_wsFunction;
		/** The address of the caret. */
		uint64_t															m_ui64Caret = 0;
		/** True if there is a caret. */
		bool																m_bCaret = false;
		/** The block that holds the caret, or SIZE_MAX. */
		size_t																m_sCaretBlock = SIZE_MAX;
		/** The magnification. */
		double																m_dZoom = 1.0;
		/** The horizontal scroll position, in pixels. */
		int																	m_iScrollX = 0;
		/** The vertical scroll position, in pixels. */
		int																	m_iScrollY = 0;
		/** True while the left button is down. */
		bool																m_bPressed = false;
		/** True once the mouse moved far enough while pressed to pan. */
		bool																m_bPanning = false;
		/** The position of the mouse when the left button went down. */
		POINT																m_pPress = {};
		/** The scroll position when the left button went down. */
		POINT																m_pPressScroll = {};
		/** The block under the mouse, or SIZE_MAX. */
		size_t																m_sHotBlock = SIZE_MAX;
		/** The row under the mouse (SIZE_MAX for the header of the block). */
		size_t																m_sHotRow = SIZE_MAX;
		/** The time the last build took, in milliseconds. */
		uint64_t															m_ui64BuildTime = 0;
		/** When the last build finished (GetTickCount64()). */
		uint64_t															m_ui64BuildTick = 0;
		/** True while a rebuild is put off. */
		bool																m_bPending = false;
		/** Texts of the empty states. */
		CSecureWString														m_swsEmpty[4];
		/** Words of the heading and the blocks. */
		CSecureWString														m_swsWords[9];
		/** True while the scroll bars are being updated. */
		bool																m_bUpdatingScroll = false;


		// == Functions.
		/**
		 * Builds the graph and the text of its blocks, then lays it out.
		 *
		 * \param _bKeepView If true, the zoom and scroll position are kept (the same function was rebuilt).
		 **/
		void																Rebuild( bool _bKeepView );

		/**
		 * Builds the whole graph (the control flow, or the neighborhood in the call graph).
		 **/
		void																BuildFull();

		/**
		 * Collapses the groups, makes the text of the blocks drawn, and lays them out.
		 **/
		void																Arrange();

		/**
		 * Gets the block drawn for an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the block in m_dfgGraph, or SIZE_MAX.
		 **/
		size_t																ShownBlockOf( uint64_t _ui64Address ) const;

		/**
		 * Gets the key of the groups of the graph shown.
		 *
		 * \return Returns the address of the function, or UINT64_MAX for call graphs.
		 **/
		uint64_t															GroupKey() const { return m_ui8Mode == MX_FM_CALLS ? UINT64_MAX : m_ui64Function; }

		/**
		 * Gets the groups of the graph shown.
		 *
		 * \return Returns the groups, or nullptr if there are none.
		 **/
		std::vector<MX_GROUP_STATE> *										Groups();

		/**
		 * Groups the selected blocks (and the members of selected groups) into a new collapsed group.
		 **/
		void																GroupSelected();

		/**
		 * Collapses or expands a group, or removes it.
		 *
		 * \param _ui32Group The index of the group.
		 * \param _ui32Command MX_FC_COLLAPSE, MX_FC_EXPAND, or MX_FC_UNGROUP.
		 **/
		void																ChangeGroup( uint32_t _ui32Group, uint32_t _ui32Command );

		/**
		 * Collapses or expands every group.
		 *
		 * \param _bCollapse True to collapse, false to expand.
		 **/
		void																ChangeAllGroups( bool _bCollapse );

		/**
		 * Gets the color that marks a group.
		 *
		 * \param _ui32Group The index of the group.
		 * \return Returns the color.
		 **/
		static COLORREF														GroupColor( uint32_t _ui32Group );

		/**
		 * Gets the minimap: where it is drawn and how much it shrinks the graph.
		 *
		 * \param _rMap Receives the rectangle, in client coordinates.
		 * \param _dScale Receives the scale of the graph in the minimap.
		 * \return Returns true if the minimap is shown.
		 **/
		bool																Minimap( LSW_RECT &_rMap, double &_dScale ) const;

		/**
		 * Draws the minimap.
		 *
		 * \param _hDc The device context.
		 **/
		void																DrawMinimap( HDC _hDc ) const;

		/**
		 * Scrolls so that the point of the graph under a point of the minimap is in the center.
		 *
		 * \param _iX The horizontal position, in client coordinates.
		 * \param _iY The vertical position, in client coordinates.
		 **/
		void																CenterOnMinimap( int _iX, int _iY );

		/**
		 * Goes to a block (the start of a function, in call graphs).
		 *
		 * \param _sBlock The index of the block in m_dfgGraph.
		 **/
		void																GoToBlock( size_t _sBlock );

		/**
		 * Shows the context menu and runs the command chosen.
		 *
		 * \param _iX The horizontal position, in screen coordinates.
		 * \param _iY The vertical position, in screen coordinates.
		 * \param _sBlock The block under the mouse, or SIZE_MAX.
		 **/
		void																ShowMenu( int _iX, int _iY, size_t _sBlock );

		/**
		 * Gets the height of the heading.
		 *
		 * \return Returns the height, in pixels.
		 **/
		static int															HeaderHeight();

		/**
		 * Gets the height of the title row of a block.
		 *
		 * \return Returns the height, in unmagnified pixels.
		 **/
		static int															TitleHeight();

		/**
		 * Gets the height of an instruction row of a block.
		 *
		 * \return Returns the height, in unmagnified pixels.
		 **/
		static int															RowHeight();

		/**
		 * Gets the number of rows drawn in a block (instructions, the note of left-out instructions, and the note of how the block ends).
		 *
		 * \param _sBlock The index of the block.
		 * \return Returns the number of rows.
		 **/
		size_t																RowsOf( size_t _sBlock ) const;

		/**
		 * Gets the note drawn at the bottom of a block about how it ends.
		 *
		 * \param _sBlock The index of the block.
		 * \return Returns the note, or nullptr.
		 **/
		const CSecureWString *												EndNote( size_t _sBlock ) const;

		/**
		 * Gets the area in which the graph is drawn.
		 *
		 * \return Returns the area, in client coordinates.
		 **/
		LSW_RECT															GraphRect() const;

		/**
		 * Gets the horizontal scroll position actually used (negative to center a narrow graph).
		 *
		 * \return Returns the offset, in pixels.
		 **/
		int																	OriginX() const;

		/**
		 * Gets the vertical scroll position actually used (negative to center a short graph).
		 *
		 * \return Returns the offset, in pixels.
		 **/
		int																	OriginY() const;

		/**
		 * Converts a point of the client area to a point of the graph.
		 *
		 * \param _iX The horizontal position in the client area.
		 * \param _iY The vertical position in the client area.
		 * \param _dX Receives the horizontal position in the graph.
		 * \param _dY Receives the vertical position in the graph.
		 **/
		void																ToGraph( int _iX, int _iY, double &_dX, double &_dY ) const;

		/**
		 * Finds the block and row under a point of the client area.
		 *
		 * \param _iX The horizontal position.
		 * \param _iY The vertical position.
		 * \param _sBlock Receives the block, or SIZE_MAX.
		 * \param _sRow Receives the row of an instruction, or SIZE_MAX for the title (or the notes) of the block.
		 * \return Returns true if a block is under the point.
		 **/
		bool																HitTest( int _iX, int _iY, size_t &_sBlock, size_t &_sRow ) const;

		/**
		 * Scrolls so that a block (or one of its rows) is in view.
		 *
		 * \param _sBlock The block.
		 * \param _sRow The row, or SIZE_MAX for the title of the block.
		 * \param _bCenter If true, the block is centered horizontally and placed near the top even if part of it is in view.
		 **/
		void																EnsureVisible( size_t _sBlock, size_t _sRow, bool _bCenter );

		/**
		 * Sets the magnification, keeping a point of the client area over the same point of the graph.
		 *
		 * \param _dZoom The magnification.
		 * \param _iAnchorX The horizontal position of the point.
		 * \param _iAnchorY The vertical position of the point.
		 **/
		void																SetZoom( double _dZoom, int _iAnchorX, int _iAnchorY );

		/**
		 * Gets the magnification that shows the whole graph (at most 100%).
		 *
		 * \return Returns the magnification.
		 **/
		double																FitZoom() const;

		/**
		 * Scrolls to a position (which is clamped).
		 *
		 * \param _iX The horizontal position.
		 * \param _iY The vertical position.
		 **/
		void																ScrollTo( int _iX, int _iY );

		/**
		 * Updates the scroll bars.
		 **/
		void																UpdateScroll();

		/**
		 * Gets the color of an edge.
		 *
		 * \param _ui8Kind The CDisasmFlowGraph::MX_EDGE_KINDS.
		 * \return Returns the color.
		 **/
		static COLORREF														EdgeColor( uint8_t _ui8Kind );

		/**
		 * Draws a block.
		 *
		 * \param _hDc The device context.
		 * \param _sBlock The index of the block.
		 **/
		void																DrawBlock( HDC _hDc, size_t _sBlock ) const;

		/**
		 * Draws the heading.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		void																DrawHeading( HDC _hDc, const LSW_RECT &_rClient ) const;

		/**
		 * Draws the panel.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void														Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Handles WM_SIZE.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles WM_VSCROLL.
		 *
		 * \param _uScrollPos The position.
		 * \param _uScrollType The request.
		 * \param _pwWidget The scroll bar control, or nullptr.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													VScroll( USHORT _uScrollPos, USHORT _uScrollType, CWidget * _pwWidget ) override;

		/**
		 * Handles WM_HSCROLL.
		 *
		 * \param _uScrollPos The position.
		 * \param _uScrollType The request.
		 * \param _pwWidget The scroll bar control, or nullptr.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													HScroll( USHORT _uScrollPos, USHORT _uScrollType, CWidget * _pwWidget ) override;

		/**
		 * Handles WM_MOUSEWHEEL (scrolls; with Shift, scrolls sideways; with Ctrl, zooms).
		 *
		 * \param _dwVirtKeys The keys and the wheel delta.
		 * \param _pCursorPos The cursor, in screen coordinates.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSEHWHEEL.
		 *
		 * \param _dwVirtKeys The keys and the wheel delta.
		 * \param _pCursorPos The cursor, in screen coordinates.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseHWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONDOWN.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONUP (a click that did not pan goes to the instruction under the mouse).
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonUp( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONDBLCLK (follows a block outside the function, or switches between 100% and the whole graph).
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDblClk( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSEMOVE.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_MOUSELEAVE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MouseLeave() override;

		/**
		 * Handles WM_CAPTURECHANGED.
		 *
		 * \param _pwNewCaptureOwner The window that has the mouse now.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													CaptureChanged( CWidget * _pwNewCaptureOwner ) override;

		/**
		 * Handles WM_SETCURSOR.
		 *
		 * \param _pwControl The window under the cursor.
		 * \param _wHitTest The hit-test code.
		 * \param _wIdent The message that caused it.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													SetCursor( CWidget * _pwControl, WORD _wHitTest, WORD _wIdent ) override;

		/**
		 * Handles WM_KEYDOWN.
		 *
		 * \param _uiKeyCode The key.
		 * \param _uiFlags The flags.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * Handles WM_TIMER.
		 *
		 * \param _uiptrId The timer.
		 * \param _tpProc The callback.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc ) override;

		/**
		 * Handles WM_CONTEXTMENU.
		 *
		 * \param _pwControl The control.
		 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
		 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;

		/**
		 * Gets the keys the panel handles.
		 *
		 * \param _wKey The key.
		 * \return Returns DLGC_WANTARROWS | DLGC_WANTCHARS.
		 **/
		virtual WORD														GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS | DLGC_WANTCHARS; }
	};

}	// namespace mx
