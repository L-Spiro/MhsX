#pragma once

#include "MXPeControls.h"

#include <set>
#include <functional>
#include <vector>

namespace mx {

	/**
	 * Shows how the parts of an image are laid out, as one or more labeled bars (such as the file and the memory image).
	 * Clicking a part that has an ID selects it.
	 **/
	class CPeImageMap : public CPeControl {
	public :
		CPeImageMap( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A part of a bar. */
		struct MX_SEGMENT {
			uint64_t													ui64Start = 0;								/**< The start of the part. */
			uint64_t													ui64Size = 0;								/**< The size of the part. */
			COLORREF													crColor = 0;								/**< The color of the part. */
			CSecureWString												swsLabel;									/**< The name of the part (drawn when it fits). */
			CSecureWString												swsDetails;									/**< The details shown when the part is hovered. */
			uint32_t													ui32Id = 0xFFFFFFFF;						/**< The ID reported when the part is clicked, or 0xFFFFFFFF. */
			bool														bHatched = false;							/**< If true, the part is drawn with diagonal stripes. */
		};

		/** A bar. */
		struct MX_ROW {
			CSecureWString												swsLabel;									/**< The label at the left of the bar. */
			uint64_t													ui64Total = 0;								/**< The size the whole bar represents. */
			std::vector<MX_SEGMENT>										vSegments;									/**< The parts, which should not overlap. */
		};

		/** An entry in the legend. */
		struct MX_LEGEND {
			COLORREF													crColor = 0;								/**< The color. */
			CSecureWString												swsText;									/**< The text. */
			bool														bHatched = false;							/**< If true, the swatch is drawn with diagonal stripes. */
		};


		// == Functions.
		/**
		 * Sets the content.
		 *
		 * \param _swsTitle The title at the top left.
		 * \param _vRows The bars.
		 * \param _vLegend The legend shown under the bars.
		 * \param _swsHint The text shown at the top right while nothing is hovered.
		 **/
		void															SetContent( const CSecureWString &_swsTitle, const std::vector<MX_ROW> &_vRows,
			const std::vector<MX_LEGEND> &_vLegend, const CSecureWString &_swsHint );

		/**
		 * Highlights the parts with a given ID.
		 *
		 * \param _ui32Id The ID, or 0xFFFFFFFF to highlight nothing.
		 **/
		void															SetSelectedId( uint32_t _ui32Id );

		/**
		 * Gets the height the control needs at a given width.
		 *
		 * \param _iWidth The width of the control in pixels.
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight( int _iWidth ) const;

		/**
		 * Sets the function called when a part with an ID is clicked.
		 *
		 * \param _fFunc The function, which receives the ID of the part.
		 **/
		void															SetOnSelect( const std::function<void ( uint32_t )> &_fFunc ) { m_fOnSelect = _fFunc; }


	protected :
		// == Members.
		/** The title at the top left. */
		CSecureWString													m_swsTitle;
		/** The bars. */
		std::vector<MX_ROW>												m_vRows;
		/** The legend shown under the bars. */
		std::vector<MX_LEGEND>											m_vLegend;
		/** The text shown at the top right while nothing is hovered. */
		CSecureWString													m_swsHint;
		/** The ID of the highlighted parts, or 0xFFFFFFFF. */
		uint32_t														m_ui32Selected = 0xFFFFFFFF;
		/** The bar under the mouse, or SIZE_MAX. */
		size_t															m_sHotRow = SIZE_MAX;
		/** The part under the mouse, or SIZE_MAX. */
		size_t															m_sHotSeg = SIZE_MAX;
		/** The function called when a part with an ID is clicked. */
		std::function<void ( uint32_t )>								m_fOnSelect;


		// == Functions.
		/**
		 * Gets the width of the label column.
		 *
		 * \param _hDc A device context used to measure the labels.
		 * \return Returns the width in pixels.
		 **/
		int																LabelWidth( HDC _hDc ) const;

		/**
		 * Gets the rectangle of a bar.
		 *
		 * \param _sRow The bar.
		 * \param _rClient The client rectangle.
		 * \param _iLabelW The width of the label column.
		 * \return Returns the rectangle of the bar.
		 **/
		LSW_RECT														BarRect( size_t _sRow, const LSW_RECT &_rClient, int _iLabelW ) const;

		/**
		 * Gets the horizontal extent of a part.
		 *
		 * \param _sRow The bar.
		 * \param _sSeg The part.
		 * \param _rBar The rectangle of the bar.
		 * \param _iLeft Receives the left edge.
		 * \param _iRight Receives the right edge.
		 * \return Returns false if the part does not exist.
		 **/
		bool															SegmentSpan( size_t _sRow, size_t _sSeg, const LSW_RECT &_rBar, int &_iLeft, int &_iRight ) const;

		/**
		 * Finds the part at a point.
		 *
		 * \param _iX The horizontal position in client coordinates.
		 * \param _iY The vertical position in client coordinates.
		 * \param _sRow Receives the bar, or SIZE_MAX.
		 * \param _sSeg Receives the part, or SIZE_MAX.
		 * \return Returns true if a part is at the point.
		 **/
		bool															HitTest( int _iX, int _iY, size_t &_sRow, size_t &_sSeg ) const;

		/**
		 * Computes the position of each legend entry.
		 *
		 * \param _hDc A device context used to measure the text.
		 * \param _iLeft The left edge of the legend.
		 * \param _iRight The right edge of the legend.
		 * \param _iTop The top of the first line of the legend.
		 * \param _iBottom Receives the bottom of the last line of the legend.
		 * \return Returns the rectangle of each entry (swatch and text).
		 **/
		std::vector<LSW_RECT>											LegendRects( HDC _hDc, int _iLeft, int _iRight, int _iTop, int &_iBottom ) const;

		/**
		 * Fills a rectangle with a color and, optionally, diagonal stripes.
		 *
		 * \param _hDc The device context.
		 * \param _rRect The rectangle.
		 * \param _crColor The color.
		 * \param _bHatched If true, stripes are drawn over the color.
		 **/
		static void														FillPart( HDC _hDc, const LSW_RECT &_rRect, COLORREF _crColor, bool _bHatched );

		/**
		 * Gets the top of the first bar.
		 *
		 * \return Returns the top of the first bar in client coordinates.
		 **/
		static int														BarsTop();

		/**
		 * Gets the height of a bar.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														BarHeight() { return Scale( 28 ); }

		/**
		 * Gets the space between bars.
		 *
		 * \return Returns the space in pixels.
		 **/
		static int														BarGap() { return Scale( 8 ); }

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

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_SETCURSOR.
		 **/
		virtual LSW_HANDLED												SetCursor( CWidget * _pwControl, WORD _wHitTest, WORD _wIdent ) override;
	};


	/**
	 * An owner-drawn table with a header, sortable columns, a color swatch on each row, and a single selection.
	 **/
	class CPeTable : public CPeControl {
	public :
		CPeTable( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A column. */
		struct MX_COLUMN {
			CSecureWString												swsTitle;									/**< The title. */
			int															iWidth = 80;								/**< The width at 96 DPI (the minimum width of a stretched column). */
			bool														bRight = false;								/**< If true, the text is right-aligned. */
			bool														bMono = false;								/**< If true, the text uses the monospaced font. */
			bool														bStretch = false;							/**< If true, the column takes the remaining width. */
			bool														bTextSort = false;							/**< If true, the column sorts by its text instead of the sort values of the rows. */
			bool														bBold = false;								/**< If true, the text uses the bold font. */
		};

		/** A row. */
		struct MX_ROW {
			uint32_t													ui32Id = 0;									/**< The ID of the row. */
			std::vector<CSecureWString>									vCells;										/**< The text of each column. */
			std::vector<uint64_t>										vSortKeys;									/**< The sort value of each column (rows without one sort by text). */
			bool														bSwatch = false;							/**< If true, a color swatch is drawn before the first cell. */
			COLORREF													crSwatch = 0;								/**< The color of the swatch. */
			std::vector<COLORREF>										vColors;									/**< The text color of each column (CLR_INVALID or a missing entry uses the normal color). */
			std::vector<CSecureWString>									vNotes;										/**< Secondary text drawn after the text of each column in a smaller, lighter font. */
			std::vector<wchar_t>										vIcons;										/**< A Segoe MDL2 Assets glyph drawn before the text of each column (0 for none). */
			uint32_t													ui32Indent = 0;								/**< The tree depth of the row (tree tables only). */
			uint8_t														ui8Expander = MX_E_NONE;					/**< The expander of the row (MX_EXPANDER; tree tables only). */
		};

		/** The expander states of tree rows. */
		enum MX_EXPANDER : uint8_t {
			MX_E_NONE,													/**< The row has no children. */
			MX_E_COLLAPSED,												/**< The row has hidden children. */
			MX_E_EXPANDED,												/**< The row's children are shown. */
		};


		// == Functions.
		/**
		 * Sets the columns.  The rows are removed.
		 *
		 * \param _vColumns The columns.
		 **/
		void															SetColumns( const std::vector<MX_COLUMN> &_vColumns );

		/**
		 * Sets the rows.  The selection is kept if its row is still present.
		 *
		 * \param _vRows The rows.
		 **/
		void															SetRows( const std::vector<MX_ROW> &_vRows );

		/**
		 * Selects the row with a given ID.
		 *
		 * \param _ui32Id The ID of the row, or 0xFFFFFFFF to select nothing.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															SetSelectedId( uint32_t _ui32Id, bool _bNotify );

		/**
		 * Gets the ID of the selected row.
		 *
		 * \return Returns the ID of the selected row, or 0xFFFFFFFF if nothing is selected.
		 **/
		uint32_t														SelectedId() const;

		/**
		 * Enables or disables sorting by clicking the column headers.
		 *
		 * \param _bSortable If true, clicking a header sorts by that column.
		 **/
		void															SetSortable( bool _bSortable ) { m_bSortable = _bSortable; }

		/**
		 * Sets the sort column and direction and re-sorts the rows.
		 *
		 * \param _sColumn The column, or SIZE_MAX to keep the rows in ID order.
		 * \param _bDescending If true, the rows are sorted in descending order.
		 **/
		void															SetSort( size_t _sColumn, bool _bDescending );

		/**
		 * Gets the sort column.
		 *
		 * \return Returns the sort column, or SIZE_MAX if the rows are in ID order.
		 **/
		size_t															SortColumn() const { return m_sSortCol; }

		/**
		 * Gets the sort direction.
		 *
		 * \return Returns true if the rows are sorted in descending order.
		 **/
		bool															SortDescending() const { return m_bSortDesc; }

		/**
		 * Sets the function called when the sort column or direction changes through the header.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSort( const std::function<void ()> &_fFunc ) { m_fOnSort = _fFunc; }

		/**
		 * Gets the vertical scroll position.
		 *
		 * \return Returns the scroll position in pixels.
		 **/
		int																ScrollPos() const { return m_iScrollY; }

		/**
		 * Sets the text shown when there are no rows.
		 *
		 * \param _swsText The text.
		 **/
		void															SetEmptyText( const CSecureWString &_swsText ) { m_swsEmpty = _swsText; }

		/**
		 * Gets the height needed to show a number of rows.
		 *
		 * \param _sRows The number of rows.
		 * \return Returns the height in pixels.
		 **/
		static int														HeightForRows( size_t _sRows );

		/**
		 * Gets the number of rows.
		 *
		 * \return Returns the number of rows.
		 **/
		size_t															RowCount() const { return m_vRows.size(); }

		/**
		 * Gets the table as tab-separated text (the header and every row).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called when the selection changes.
		 *
		 * \param _fFunc The function, which receives the ID of the selected row.
		 **/
		void															SetOnSelect( const std::function<void ( uint32_t )> &_fFunc ) { m_fOnSelect = _fFunc; }

		/**
		 * Sets the function called when a row is double-clicked or Enter is pressed.
		 *
		 * \param _fFunc The function, which receives the ID of the row.
		 **/
		void															SetOnActivate( const std::function<void ( uint32_t )> &_fFunc ) { m_fOnActivate = _fFunc; }

		/**
		 * Makes the table a tree: the first column is indented by depth and shows expanders, and sorting is disabled.
		 *
		 * \param _bTree If true, the rows are drawn as a tree.
		 **/
		void															SetTree( bool _bTree );

		/**
		 * Sets the function called when an expander is clicked or Left/Right asks to collapse or expand a row.
		 *
		 * \param _fFunc The function, which receives the ID of the row and true to expand or false to collapse.
		 **/
		void															SetOnToggle( const std::function<void ( uint32_t, bool )> &_fFunc ) { m_fOnToggle = _fFunc; }

		/**
		 * Enables or disables selecting several rows (Ctrl+click, Shift+click, and Ctrl+A).
		 *
		 * \param _bMulti If true, several rows can be selected.
		 **/
		void															SetMultiSelect( bool _bMulti );

		/**
		 * Gets the IDs of the selected rows.
		 *
		 * \return Returns the IDs in display order (the focused row alone unless several rows are selected).
		 **/
		std::vector<uint32_t>											SelectedIds() const;

		/**
		 * Selects every row (multi-select tables only).
		 **/
		void															SelectAll();

		/**
		 * Gets the text of the selected rows.
		 *
		 * \return Returns one line per selected row, with tab-separated cells.
		 **/
		CSecureWString													SelectedText() const;

		/**
		 * Gets the IDs of the rows in display order.
		 *
		 * \return Returns the IDs.
		 **/
		std::vector<uint32_t>											RowIds() const {
			std::vector<uint32_t> vRet;
			vRet.reserve( m_vRows.size() );
			for ( const auto & aRow : m_vRows ) { vRet.push_back( aRow.ui32Id ); }
			return vRet;
		}

		/**
		 * Sets the function called on WM_CONTEXTMENU after the row under the cursor is selected.
		 *
		 * \param _fFunc The function, which receives the screen position (-1, -1 for the keyboard) and returns true if it showed its own menu.
		 **/
		void															SetOnContextMenu( const std::function<bool ( INT, INT )> &_fFunc ) { m_fOnContextMenu = _fFunc; }


	protected :
		// == Members.
		/** The columns. */
		std::vector<MX_COLUMN>											m_vColumns;
		/** The rows, in display order. */
		std::vector<MX_ROW>												m_vRows;
		/** The text shown when there are no rows. */
		CSecureWString													m_swsEmpty;
		/** The selected row, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The row under the mouse, or SIZE_MAX. */
		size_t															m_sHot = SIZE_MAX;
		/** The column by which the rows are sorted, or SIZE_MAX to keep them in ID order. */
		size_t															m_sSortCol = SIZE_MAX;
		/** True if the rows are sorted in descending order. */
		bool															m_bSortDesc = false;
		/** The function called when the selection changes. */
		std::function<void ( uint32_t )>								m_fOnSelect;
		/** The function called when a row is double-clicked or Enter is pressed. */
		std::function<void ( uint32_t )>								m_fOnActivate;
		/** The function called when the sort changes through the header. */
		std::function<void ()>											m_fOnSort;
		/** True if clicking a header sorts the rows. */
		bool															m_bSortable = true;
		/** True if the rows are drawn as a tree. */
		bool															m_bTree = false;
		/** The function called when a row is expanded or collapsed. */
		std::function<void ( uint32_t, bool )>							m_fOnToggle;
		/** True if several rows can be selected. */
		bool															m_bMulti = false;
		/** The IDs of rows selected in addition to the focused row (multi-select tables). */
		std::set<uint32_t>												m_sMarked;
		/** The row a Shift+click range starts from. */
		size_t															m_sAnchor = SIZE_MAX;
		/** The function called on WM_CONTEXTMENU. */
		std::function<bool ( INT, INT )>								m_fOnContextMenu;


		// == Functions.
		/**
		 * Gets the height of a row.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														RowHeight();

		/**
		 * Gets the height of the header.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														HeaderHeight();

		/**
		 * Gets the edges of the columns.
		 *
		 * \param _iWidth The width of the client area.
		 * \return Returns the left edge of each column followed by the right edge of the last column.
		 **/
		std::vector<int>												ColumnEdges( int _iWidth ) const;

		/**
		 * Gets a row as tab-separated text.
		 *
		 * \param _sIdx The row.
		 * \return Returns the text.
		 **/
		CSecureWString													RowText( size_t _sIdx ) const;

		/**
		 * Sorts the rows by the sort column.
		 **/
		void															Sort();

		/**
		 * Finds the row at a point.
		 *
		 * \param _iY The vertical position in client coordinates.
		 * \return Returns the row or SIZE_MAX.
		 **/
		size_t															RowAt( int _iY ) const;

		/**
		 * Selects a row.
		 *
		 * \param _sIdx The row.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															Select( size_t _sIdx, bool _bNotify );

		/**
		 * Gets the horizontal span of the expander of a tree row.
		 *
		 * \param _sIdx The row.
		 * \param _iLeft Receives the left edge in client coordinates.
		 * \param _iRight Receives the right edge in client coordinates.
		 * \return Returns true if the row has an expander.
		 **/
		bool															ExpanderSpan( size_t _sIdx, int &_iLeft, int &_iRight ) const;

		/**
		 * Gets the width of one level of tree indentation.
		 *
		 * \return Returns the width in pixels.
		 **/
		static int														IndentWidth();

		/**
		 * Scrolls so that a row is visible.
		 *
		 * \param _sIdx The row.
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
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_LBUTTONDBLCLK.
		 **/
		virtual LSW_HANDLED												LButtonDblClk( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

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

		/**
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};


	/**
	 * Groups of label/value pairs laid out in one or two columns.
	 **/
	class CPePropertyGrid : public CPeControl {
	public :
		CPePropertyGrid( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A label/value pair. */
		struct MX_PROPERTY {
			CSecureWString												swsLabel;									/**< The label. */
			CSecureWString												swsValue;									/**< The value. */
			bool														bMono = false;								/**< If true, the value uses the monospaced font. */
		};

		/** A group of pairs. */
		struct MX_GROUP {
			CSecureWString												swsTitle;									/**< The title of the group. */
			std::vector<MX_PROPERTY>									vProperties;								/**< The pairs. */
			CSecureWString												swsNote;									/**< Wrapped text shown in a tinted box after the pairs, or empty. */
			COLORREF													crNote = CLR_INVALID;						/**< The color of the note's bar (CLR_INVALID for the accent color). */
		};


		// == Functions.
		/**
		 * Sets the groups.
		 *
		 * \param _vGroups The groups.
		 **/
		void															SetGroups( const std::vector<MX_GROUP> &_vGroups );

		/**
		 * Gets the height needed at a given width.
		 *
		 * \param _iWidth The width in pixels.
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight( int _iWidth ) const;

		/**
		 * Gets every group as text.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;


	protected :
		// == Types.
		/** The position of a pair. */
		struct MX_CELL {
			size_t														sGroup;										/**< The group. */
			size_t														sProp;										/**< The pair, or SIZE_MAX for the title of the group. */
			LSW_RECT													rRect;										/**< The rectangle in client coordinates. */
		};


		// == Members.
		/** The groups. */
		std::vector<MX_GROUP>											m_vGroups;
		/** The group of the pair under the mouse, or SIZE_MAX. */
		size_t															m_sHotGroup = SIZE_MAX;
		/** The pair under the mouse, or SIZE_MAX. */
		size_t															m_sHotProp = SIZE_MAX;


		// == Functions.
		/**
		 * Computes the position of every title and pair.
		 *
		 * \param _iWidth The width in pixels.
		 * \param _iHeight Receives the height needed.
		 * \return Returns the positions.
		 **/
		std::vector<MX_CELL>											Arrange( int _iWidth, int &_iHeight ) const;

		/**
		 * Finds the pair at a point.
		 *
		 * \param _iX The horizontal position in client coordinates.
		 * \param _iY The vertical position in client coordinates.
		 * \param _sGroup Receives the group.
		 * \param _sProp Receives the pair.
		 * \return Returns true if a pair is at the point.
		 **/
		bool															HitTest( int _iX, int _iY, size_t &_sGroup, size_t &_sProp ) const;

		/**
		 * Gets the height of the title of a group.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														TitleHeight();

		/**
		 * Gets the height of a pair.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														PropertyHeight();

		/**
		 * Gets the height of the box of a note.
		 *
		 * \param _swsNote The text of the note.
		 * \param _iWidth The width of the box.
		 * \return Returns the height in pixels.
		 **/
		int																NoteHeight( const CSecureWString &_swsNote, int _iWidth ) const;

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

		/**
		 * WM_LBUTTONDBLCLK.
		 **/
		virtual LSW_HANDLED												LButtonDblClk( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_CONTEXTMENU.
		 **/
		virtual LSW_HANDLED												ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;
	};

	/**
	 * A row of flat tabs with an underline under the selected tab.
	 **/
	class CPeTabStrip : public CPeControl {
	public :
		CPeTabStrip( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Functions.
		/**
		 * Sets the tabs.
		 *
		 * \param _vTabs The text of each tab.
		 **/
		void															SetTabs( const std::vector<CSecureWString> &_vTabs );

		/**
		 * Selects a tab.
		 *
		 * \param _sIdx The tab.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															SetSelected( size_t _sIdx, bool _bNotify );

		/**
		 * Gets the selected tab.
		 *
		 * \return Returns the selected tab.
		 **/
		size_t															Selected() const { return m_sSel; }

		/**
		 * Gets the height the control needs.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														PreferredHeight();

		/**
		 * Sets the function called when the selected tab changes.
		 *
		 * \param _fFunc The function, which receives the selected tab.
		 **/
		void															SetOnSelect( const std::function<void ( size_t )> &_fFunc ) { m_fOnSelect = _fFunc; }


	protected :
		// == Members.
		/** The text of each tab. */
		std::vector<CSecureWString>										m_vTabs;
		/** The selected tab. */
		size_t															m_sSel = 0;
		/** The tab under the mouse, or SIZE_MAX. */
		size_t															m_sHot = SIZE_MAX;
		/** The function called when the selected tab changes. */
		std::function<void ( size_t )>									m_fOnSelect;


		// == Functions.
		/**
		 * Gets the rectangle of each tab.
		 *
		 * \param _hDc A device context used to measure the text.
		 * \return Returns the rectangles.
		 **/
		std::vector<LSW_RECT>											TabRects( HDC _hDc ) const;

		/**
		 * Finds the tab at a point.
		 *
		 * \param _iX The horizontal position in client coordinates.
		 * \return Returns the tab or SIZE_MAX.
		 **/
		size_t															TabAt( int _iX ) const;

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
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
