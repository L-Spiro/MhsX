#pragma once

#include "../Disassembler/MXDisasmDocument.h"
#include "../MXMhsX.h"
#include "../PE/MXPeControls.h"
#include "../Strings/MXSecureWString.h"

#include <Docking/LSWDockable.h>
#include <LSWWin.h>

#include <cstdint>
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
		};

		/** A row of a key/value list. */
		struct MX_ROW {
			CSecureWString													swsLabel;												/**< The label (empty for a heading row). */
			std::vector<MX_RUN>												vValue;													/**< The value. */
			CSecureWString													swsHeading;												/**< The heading (if swsLabel is empty). */
			bool															bMono = true;											/**< True to draw the value in the monospaced font. */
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
		 * \return Returns the right of the text.
		 **/
		static int															DrawRuns( HDC _hDc, const std::vector<MX_RUN> &_vRuns, int _iX, int _iY, int _iH, int _iMaxX, MX_FONTS _fFont );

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

}	// namespace mx
