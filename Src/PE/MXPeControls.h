#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <Helpers/LSWHelpers.h>
#include <LSWWin.h>
#include <Widget/LSWWidget.h>

#include <functional>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * The base of the custom controls used by PE Works.  Gives each control a shared window class, double-buffered painting, a
	 *	shared set of fonts and colors, DPI scaling, and optional vertical scrolling.
	 **/
	class CPeControl : public lsw::CWidget {
	public :
		CPeControl( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );
		~CPeControl();


		// == Enumerations.
		/** The shared fonts. */
		enum MX_FONTS : uint32_t {
			MX_F_NORMAL,												/**< The message font. */
			MX_F_SMALL,													/**< A smaller message font (labels). */
			MX_F_BOLD,													/**< A semibold message font (values). */
			MX_F_HEADING,												/**< A larger semibold font (headings). */
			MX_F_TITLE,													/**< A large bold font (titles). */
			MX_F_ICON,													/**< The icon font (Segoe MDL2 Assets), or NULL if it is not installed. */
			MX_F_MONO,													/**< A monospaced font (Consolas) for addresses and sizes. */
			MX_F_TOTAL
		};

		/** The status of a line or badge, which decides its color. */
		enum MX_STATUS : uint32_t {
			MX_S_NONE,													/**< No status dot. */
			MX_S_GOOD,													/**< Green. */
			MX_S_WARNING,												/**< Amber. */
			MX_S_BAD,													/**< Red. */
			MX_S_NEUTRAL,												/**< Gray. */
		};


		// == Types.
		/** The shared colors (derived from the system colors). */
		struct MX_COLORS {
			COLORREF													crBack;										/**< The window background. */
			COLORREF													crText;										/**< The window text. */
			COLORREF													crSubtle;									/**< Labels and secondary text. */
			COLORREF													crPanel;									/**< The navigation panel. */
			COLORREF													crCard;										/**< The background of cards (tiles, expanders). */
			COLORREF													crBorder;									/**< Card borders and dividers. */
			COLORREF													crHover;									/**< The background of hovered items. */
			COLORREF													crAccent;									/**< The accent (selection) color. */
			COLORREF													crSelected;									/**< The background of the selected item. */
			COLORREF													crDisabled;									/**< Disabled text. */
			COLORREF													crGood;										/**< MX_S_GOOD. */
			COLORREF													crWarning;									/**< MX_S_WARNING. */
			COLORREF													crBad;										/**< MX_S_BAD. */
		};


		// == Functions.
		/**
		 * Gets the shared colors.
		 *
		 * \return Returns the shared colors.
		 **/
		static const MX_COLORS &										Colors();

		/**
		 * Gets a shared font.  The fonts exist while any PE Works control exists.
		 *
		 * \param _fFont The font.
		 * \return Returns the font (MX_F_ICON can be NULL).
		 **/
		static HFONT													Font( MX_FONTS _fFont );

		/**
		 * Scales a size given at 96 DPI to the system DPI.
		 *
		 * \param _iSize The size at 96 DPI.
		 * \return Returns the scaled size.
		 **/
		static int														Scale( int _iSize );

		/**
		 * Blends two colors.
		 *
		 * \param _crA The first color.
		 * \param _crB The second color.
		 * \param _dAmount How much of _crB to use (0-1).
		 * \return Returns the blended color.
		 **/
		static COLORREF													Blend( COLORREF _crA, COLORREF _crB, double _dAmount );

		/**
		 * Gets the color of a status.
		 *
		 * \param _sStatus The status.
		 * \return Returns the color.
		 **/
		static COLORREF													StatusColor( MX_STATUS _sStatus );

		/**
		 * Fills a rounded rectangle and optionally outlines it.
		 *
		 * \param _hDc The device context.
		 * \param _rRect The rectangle.
		 * \param _iRadius The corner radius.
		 * \param _crFill The fill color.
		 * \param _crBorder The border color.
		 * \param _bBorder If true, the border is drawn.
		 **/
		static void														FillRoundRect( HDC _hDc, const LSW_RECT &_rRect, int _iRadius, COLORREF _crFill, COLORREF _crBorder, bool _bBorder );

		/**
		 * Draws text in a rectangle.
		 *
		 * \param _hDc The device context.
		 * \param _pwcText The text.
		 * \param _rRect The rectangle.
		 * \param _fFont The font.
		 * \param _crColor The color.
		 * \param _uiFormat DrawTextW() flags.
		 **/
		static void														Text( HDC _hDc, const wchar_t * _pwcText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat );

		/**
		 * Measures the width of a line of text.
		 *
		 * \param _hDc The device context.
		 * \param _pwcText The text.
		 * \param _fFont The font.
		 * \return Returns the width of the text in pixels.
		 **/
		static int														TextWidth( HDC _hDc, const wchar_t * _pwcText, MX_FONTS _fFont );

		/**
		 * Gets the height of a line of text in a font.
		 *
		 * \param _fFont The font.
		 * \return Returns the height of the font in pixels.
		 **/
		static int														FontHeight( MX_FONTS _fFont );

		/**
		 * Draws an icon from the icon font.  Nothing is drawn if the icon font is not installed.
		 *
		 * \param _hDc The device context.
		 * \param _wcIcon The icon (a character of Segoe MDL2 Assets).
		 * \param _rRect The rectangle in which to center the icon.
		 * \param _crColor The color.
		 **/
		static void														Icon( HDC _hDc, wchar_t _wcIcon, const LSW_RECT &_rRect, COLORREF _crColor );

		/**
		 * Copies text to the clipboard.
		 *
		 * \param _hWnd The window that owns the clipboard while it is changed.
		 * \param _swsText The text.
		 * \return Returns true if the text was copied.
		 **/
		static bool														CopyText( HWND _hWnd, const CSecureWString &_swsText );

		/**
		 * Builds the layout of a child control of this class.
		 *
		 * \param _wId The ID of the control.
		 * \param _dwStyle The window style (WS_CHILD and WS_VISIBLE are added).
		 * \return Returns the layout.
		 **/
		static LSW_WIDGET_LAYOUT										ChildLayout( WORD _wId, DWORD _dwStyle = 0 );

		/**
		 * Moves and sizes the control.
		 *
		 * \param _iX The new left position in the parent's client area.
		 * \param _iY The new top position in the parent's client area.
		 * \param _iW The new width.
		 * \param _iH The new height.
		 **/
		void															Place( int _iX, int _iY, int _iW, int _iH );

		/**
		 * Gets the vertical scroll position.
		 *
		 * \return Returns the vertical scroll position in pixels.
		 **/
		int																ScrollY() const { return m_iScrollY; }

		/**
		 * Sets the vertical scroll position (clamped to the content).
		 *
		 * \param _iY The new vertical scroll position in pixels.
		 **/
		void															SetScrollY( int _iY );

		/**
		 * Releases the shared window class, fonts, and colors.  Called when PE Works shuts down.
		 **/
		static void														ShutDown();


	protected :
		// == Members.
		/** The height of the scrollable content, or 0 if the control does not scroll. */
		int																m_iContentH = 0;
		/** The vertical scroll position. */
		int																m_iScrollY = 0;
		/** True while the control has the keyboard focus. */
		bool															m_bFocused = false;
		/** True while the mouse is tracked for WM_MOUSELEAVE. */
		bool															m_bTrackingMouse = false;
		/** True if the control was created with WS_VSCROLL (the scroll bar is hidden while the content fits). */
		bool															m_bCanScroll = false;

		/** The window class shared by all PE Works controls. */
		static ATOM														m_aAtom;
		/** The number of PE Works controls that exist. */
		static uint32_t													m_ui32Count;
		/** The shared fonts. */
		static HFONT													m_hFonts[MX_F_TOTAL];
		/** The heights of the shared fonts. */
		static int														m_iFontHeights[MX_F_TOTAL];
		/** The shared colors. */
		static MX_COLORS												m_cColors;
		/** True once m_cColors has been filled. */
		static bool														m_bColors;
		/** The system DPI. */
		static int														m_iDpi;


		// == Functions.
		/**
		 * Draws the control into an off-screen bitmap.  The background has already been filled with Colors().crBack.
		 *
		 * \param _hDc The off-screen device context.
		 * \param _rClient The client rectangle.
		 **/
		virtual void													Draw( HDC /*_hDc*/, const LSW_RECT &/*_rClient*/ ) {}

		/**
		 * Called after the vertical scroll position changes.
		 **/
		virtual void													Scrolled() {}

		/**
		 * Sets the height of the scrollable content and updates the scroll bar.
		 *
		 * \param _iHeight The height of the content in pixels.
		 **/
		void															SetContentHeight( int _iHeight );

		/**
		 * Starts tracking the mouse so that MouseLeave() is called.
		 **/
		void															TrackMouse();

		/**
		 * Gets the background color used when the off-screen bitmap is cleared.
		 *
		 * \return Returns the background color.
		 **/
		virtual COLORREF												BackColor() const { return Colors().crBack; }

		/**
		 * WM_PAINT.
		 **/
		virtual LSW_HANDLED												Paint() override;

		/**
		 * WM_ERASEBKGND.
		 **/
		virtual LSW_HANDLED												EraseBkgnd( HDC /*_hDc*/ ) override { return LSW_H_HANDLED; }

		/**
		 * WM_VSCROLL.
		 **/
		virtual LSW_HANDLED												VScroll( USHORT _uScrollPos, USHORT _uScrollType, CWidget * _pwWidget ) override;

		/**
		 * WM_MOUSEWHEEL.
		 **/
		virtual LSW_HANDLED												MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_CTLCOLORSTATIC (gives native check boxes and labels the background of the control).
		 **/
		virtual LSW_HANDLED												CtlColorStatic( HDC _hDc, CWidget * _pwControl, HBRUSH &_hBrush ) override;

		/**
		 * WM_SETFOCUS.
		 **/
		virtual LSW_HANDLED												SetFocus( HWND _hPrevFocus ) override;

		/**
		 * WM_KILLFOCUS.
		 **/
		virtual LSW_HANDLED												KillFocus( HWND _hNewFocus ) override;

		/**
		 * WM_MOUSELEAVE.
		 **/
		virtual LSW_HANDLED												MouseLeave() override;

		/**
		 * Registers the shared window class if needed and sets it in a layout.
		 *
		 * \param _wlLayout The layout.
		 * \return Returns a copy of the layout using the shared window class.
		 **/
		static LSW_WIDGET_LAYOUT										PrepareLayout( const LSW_WIDGET_LAYOUT &_wlLayout );

		/**
		 * Creates the shared fonts.
		 **/
		static void														CreateFonts();

		/**
		 * Destroys the shared fonts.
		 **/
		static void														DestroyFonts();
	};


	/**
	 * A vertical list of pages with icons, used to switch between the pages of a PE file.  Disabled items are drawn grayed and cannot
	 *	be selected.  Heading items group the pages.
	 **/
	class CPeNavList : public CPeControl {
	public :
		CPeNavList( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** An item in the list. */
		struct MX_ITEM {
			uint32_t													ui32Id = 0;									/**< The page ID (unused for headings). */
			wchar_t														wcIcon = 0;									/**< The icon (a character of Segoe MDL2 Assets), or 0. */
			CSecureWString												swsText;									/**< The text. */
			bool														bEnabled = true;							/**< If false, the item is grayed and cannot be selected. */
			bool														bHeading = false;							/**< If true, the item is a group heading. */
			CSecureWString												swsBadge;									/**< A count shown at the right of the item, or an empty string. */
		};


		// == Functions.
		/**
		 * Sets the items.
		 *
		 * \param _vItems The items.
		 **/
		void															SetItems( const std::vector<MX_ITEM> &_vItems );

		/**
		 * Sets the badge of an item.
		 *
		 * \param _ui32Id The ID of the item.
		 * \param _swsBadge The badge text, or an empty string to remove the badge.
		 **/
		void															SetBadge( uint32_t _ui32Id, const CSecureWString &_swsBadge );

		/**
		 * Selects the item with a given page ID.
		 *
		 * \param _ui32Id The page ID.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															SetSelectedId( uint32_t _ui32Id, bool _bNotify );

		/**
		 * Gets the page ID of the selected item.
		 *
		 * \return Returns the page ID of the selected item, or 0xFFFFFFFF if nothing is selected.
		 **/
		uint32_t														SelectedId() const;

		/**
		 * Sets the function called when the user selects an item.
		 *
		 * \param _fFunc The function, which receives the page ID.
		 **/
		void															SetOnSelect( const std::function<void ( uint32_t )> &_fFunc ) { m_fOnSelect = _fFunc; }


	protected :
		// == Members.
		/** The items. */
		std::vector<MX_ITEM>											m_vItems;
		/** The selected item, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The item under the mouse, or SIZE_MAX. */
		size_t															m_sHot = SIZE_MAX;
		/** The function called when the user selects an item. */
		std::function<void ( uint32_t )>								m_fOnSelect;


		// == Functions.
		/**
		 * Gets the rectangle of an item in client coordinates (scrolling applied).
		 *
		 * \param _sIdx The item.
		 * \return Returns the rectangle of the item.
		 **/
		LSW_RECT														ItemRect( size_t _sIdx ) const;

		/**
		 * Gets the height of an item.
		 *
		 * \param _sIdx The item.
		 * \return Returns the height of the item in pixels.
		 **/
		int																ItemHeight( size_t _sIdx ) const;

		/**
		 * Finds the item at a point.
		 *
		 * \param _iX The horizontal position in client coordinates.
		 * \param _iY The vertical position in client coordinates.
		 * \return Returns the item or SIZE_MAX.
		 **/
		size_t															HitTest( int _iX, int _iY ) const;

		/**
		 * Selects an item.
		 *
		 * \param _sIdx The item.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															Select( size_t _sIdx, bool _bNotify );

		/**
		 * Scrolls so that an item is visible.
		 *
		 * \param _sIdx The item.
		 **/
		void															EnsureVisible( size_t _sIdx );

		/**
		 * Recomputes the height of the content.
		 **/
		void															UpdateContent();

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * The background color.
		 **/
		virtual COLORREF												BackColor() const override { return Colors().crPanel; }

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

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


	/**
	 * A card showing a label and a value (and optionally a note).  Double-click or right-click it to copy the value.
	 **/
	class CPeInfoTile : public CPeControl {
	public :
		CPeInfoTile( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Functions.
		/**
		 * Sets the text of the tile.
		 *
		 * \param _swsLabel The label.
		 * \param _swsValue The value.
		 * \param _swsNote A note shown under the value, or an empty string.
		 * \param _sStatus The status, shown as a dot before the note.
		 **/
		void															SetText( const CSecureWString &_swsLabel, const CSecureWString &_swsValue, const CSecureWString &_swsNote = CSecureWString(), MX_STATUS _sStatus = MX_S_NONE );

		/**
		 * Gets the height a tile needs.
		 *
		 * \param _bNote True if the tile has a note.
		 * \return Returns the height in pixels.
		 **/
		static int														PreferredHeight( bool _bNote );

		/**
		 * Determines whether the tile has a note.
		 *
		 * \return Returns true if the tile has a note.
		 **/
		bool															HasNote() const { return !m_swsNote.empty(); }

		/**
		 * Gets the text of the tile ("Label: Value (Note)") for copying.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;


	protected :
		// == Members.
		/** The label. */
		CSecureWString													m_swsLabel;
		/** The value. */
		CSecureWString													m_swsValue;
		/** The note. */
		CSecureWString													m_swsNote;
		/** The status of the note. */
		MX_STATUS														m_sStatus = MX_S_NONE;
		/** True while the mouse is over the tile. */
		bool															m_bHot = false;


		// == Functions.
		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * WM_LBUTTONDBLCLK.
		 **/
		virtual LSW_HANDLED												LButtonDblClk( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_CONTEXTMENU.
		 **/
		virtual LSW_HANDLED												ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;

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
	 * A bar showing how the file is laid out (headers, sections, overlay), with each part proportional to its size.  Hovering a part
	 *	shows its details under the bar.
	 **/
	class CPeLayoutBar : public CPeControl {
	public :
		CPeLayoutBar( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A part of the file. */
		struct MX_SEGMENT {
			uint64_t													ui64Start = 0;								/**< The file offset of the part. */
			uint64_t													ui64Size = 0;								/**< The size of the part. */
			COLORREF													crColor = 0;								/**< The color of the part. */
			CSecureWString												swsLabel;									/**< The name of the part (drawn when it fits). */
			CSecureWString												swsDetails;									/**< The details shown when the part is hovered. */
		};


		// == Functions.
		/**
		 * Sets the parts of the file.
		 *
		 * \param _vSegments The parts, which should not overlap.
		 * \param _ui64Total The size of the file.
		 * \param _swsStart The text under the left end of the bar.
		 * \param _swsEnd The text under the right end of the bar.
		 * \param _swsHint The text shown under the bar while nothing is hovered.
		 **/
		void															SetSegments( const std::vector<MX_SEGMENT> &_vSegments, uint64_t _ui64Total,
			const CSecureWString &_swsStart, const CSecureWString &_swsEnd, const CSecureWString &_swsHint );

		/**
		 * Gets the height the bar needs.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														PreferredHeight();


	protected :
		// == Members.
		/** The parts of the file. */
		std::vector<MX_SEGMENT>											m_vSegments;
		/** The size of the file. */
		uint64_t														m_ui64Total = 0;
		/** The text under the left end of the bar. */
		CSecureWString													m_swsStart;
		/** The text under the right end of the bar. */
		CSecureWString													m_swsEnd;
		/** The text shown while nothing is hovered. */
		CSecureWString													m_swsHint;
		/** The hovered part, or SIZE_MAX. */
		size_t															m_sHot = SIZE_MAX;


		// == Functions.
		/**
		 * Gets the rectangle of the bar.
		 *
		 * \param _rClient The client rectangle.
		 * \return Returns the rectangle of the bar.
		 **/
		LSW_RECT														BarRect( const LSW_RECT &_rClient ) const;

		/**
		 * Gets the horizontal extent of a part.
		 *
		 * \param _sIdx The part.
		 * \param _rBar The rectangle of the bar.
		 * \param _iLeft Receives the left edge.
		 * \param _iRight Receives the right edge.
		 **/
		void															SegmentSpan( size_t _sIdx, const LSW_RECT &_rBar, int &_iLeft, int &_iRight ) const;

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
	 * A card with a title row that expands to show a list of lines, each with an optional status dot, a label, and a value.
	 **/
	class CPeExpander : public CPeControl {
	public :
		CPeExpander( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A line shown while the card is expanded. */
		struct MX_LINE {
			MX_STATUS													sStatus = MX_S_NONE;						/**< The status dot. */
			CSecureWString												swsLabel;									/**< The label. */
			CSecureWString												swsValue;									/**< The value (right-aligned), or an empty string. */
		};


		// == Functions.
		/**
		 * Sets the content of the card.
		 *
		 * \param _swsTitle The title.
		 * \param _swsSummary The summary shown at the right of the title row.
		 * \param _sSummaryStatus The status of the summary.
		 * \param _vLines The lines shown while expanded.
		 **/
		void															SetContent( const CSecureWString &_swsTitle, const CSecureWString &_swsSummary, MX_STATUS _sSummaryStatus,
			const std::vector<MX_LINE> &_vLines );

		/**
		 * Gets the height the card needs in its current state.
		 *
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight() const;

		/**
		 * Determines whether the card is expanded.
		 *
		 * \return Returns true if the card is expanded.
		 **/
		bool															Expanded() const { return m_bExpanded; }

		/**
		 * Expands or collapses the card.
		 *
		 * \param _bExpanded True to expand the card.
		 **/
		void															SetExpanded( bool _bExpanded );

		/**
		 * Sets the function called when the card expands or collapses (so that the parent can lay out its children again).
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnToggle( const std::function<void ()> &_fFunc ) { m_fOnToggle = _fFunc; }

		/**
		 * Builds the text of the card (title, summary, and lines) for copying.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;


	protected :
		// == Members.
		/** The title. */
		CSecureWString													m_swsTitle;
		/** The summary. */
		CSecureWString													m_swsSummary;
		/** The status of the summary. */
		MX_STATUS														m_sSummaryStatus = MX_S_NONE;
		/** The lines. */
		std::vector<MX_LINE>											m_vLines;
		/** True if the card is expanded. */
		bool															m_bExpanded = false;
		/** True while the mouse is over the title row. */
		bool															m_bHot = false;
		/** The function called when the card expands or collapses. */
		std::function<void ()>											m_fOnToggle;


		// == Functions.
		/**
		 * Gets the height of the title row.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														HeaderHeight();

		/**
		 * Gets the height of a line.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														LineHeight();

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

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
		 * WM_CONTEXTMENU.
		 **/
		virtual LSW_HANDLED												ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;
	};

}	// namespace mx
