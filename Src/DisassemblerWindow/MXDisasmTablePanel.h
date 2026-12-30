#pragma once

#include "../Disassembler/MXDisasmSearch.h"
#include "../MXMhsX.h"
#include "MXDisasmPanels.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmTablePanel
	 * \brief A pane of the Disassembler window that lists things with addresses in columns that can be sorted and filtered: the names,
	 *	imports, exports, segments, and strings of what is open, the matches of a search, and the choices of Jump Anywhere.
	 **/
	class CDisasmTablePanel : public CDisasmPanel {
	public :
		CDisasmTablePanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );
		~CDisasmTablePanel();


		// == Enumerations.
		/** What the table lists. */
		enum MX_TABLE_KINDS : uint8_t {
			MX_TK_NAMES,																			/**< Names. */
			MX_TK_IMPORTS,																			/**< Imports. */
			MX_TK_EXPORTS,																			/**< Exports. */
			MX_TK_SEGMENTS,																			/**< Segments of every space. */
			MX_TK_STRINGS,																			/**< Strings. */
			MX_TK_RESULTS,																			/**< The matches of a search. */
			MX_TK_PATCHES,																			/**< The changes made to the bytes. */
			MX_TK_JUMP,																				/**< Choices of Jump Anywhere, ranked by how well they match. */
			MX_TK_TOTAL,																			/**< The number of kinds. */
		};

		/** Child IDs. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_FILTER													= 100,					/**< The filter box. */
		};

		/** Commands of the context menu of the Patches pane. */
		enum MX_PATCH_COMMANDS : WORD {
			MX_PC_GO														= 1,					/**< Go to the change. */
			MX_PC_REVERT,																			/**< Put back the original bytes. */
			MX_PC_REVERT_ALL,																		/**< Put back the original bytes of every change. */
			MX_PC_COPY,																				/**< Copy the change. */
			MX_PC_COPY_ALL,																			/**< Copy every change. */
		};

		/** Limits. */
		enum MX_TABLE_LIMITS : uint32_t {
			MX_TL_MAX_COLUMNS												= 8,					/**< The most columns. */
			MX_TL_JUMP_ROWS													= 400,					/**< The most choices Jump Anywhere shows. */
			MX_TL_STRING_CHARS												= 200,					/**< The most characters of a string shown. */
		};


		// == Types.
		/** A column. */
		struct MX_COLUMN {
			CSecureWString													swsTitle;												/**< The title. */
			int																iWeight = 1;											/**< The share of the width. */
			bool															bNumeric = false;										/**< True to sort by MX_ROW::vKeys. */
			bool															bMono = false;											/**< True to draw in the monospaced font. */
		};

		/** A row. */
		struct MX_ROW {
			std::vector<std::wstring>										vCells;													/**< The text of each column. */
			std::vector<uint64_t>											vKeys;													/**< The sort key of each numeric column. */
			uint64_t														ui64Address = 0;										/**< The address the row goes to. */
			size_t															sSpace = SIZE_MAX;										/**< The space of the address (SIZE_MAX for the space being viewed). */
			uint32_t														ui32Bank = 0xFFFFFFFFU;									/**< The bank to select, or CDisasmSource::MX_SV_NO_BANK. */
			int32_t															i32Score = 0;											/**< How well the row matches (Jump Anywhere). */
			uint32_t														ui32Id = 0;												/**< The ID of the change (MX_TK_PATCHES). */
			uint8_t															ui8Tint = 0;											/**< 1 to draw the first cell in the label color. */
			bool															bText = false;											/**< True if the row goes to what was typed rather than to ui64Address. */
			bool															bNowhere = false;										/**< True if the row has no address to go to. */
		};


		// == Functions.
		/**
		 * Sets what the table lists and fills it.
		 *
		 * \param _ui8Kind The MX_TABLE_KINDS value.
		 **/
		void																SetKind( uint8_t _ui8Kind );

		/**
		 * Gets what the table lists.
		 *
		 * \return Returns an MX_TABLE_KINDS value.
		 **/
		uint8_t																Kind() const { return m_ui8Kind; }

		/**
		 * Fills the table again if the document changed.
		 *
		 * \param _bForce If true, the table is filled again even if the document did not change.
		 **/
		void																Rebuild( bool _bForce );

		/**
		 * Shows the matches of a search (MX_TK_RESULTS).
		 *
		 * \param _swsHeading What was searched for.
		 * \param _vHits The matches.
		 * \param _bTruncated True if there were more matches than are listed.
		 **/
		void																SetResults( const CSecureWString &_swsHeading, const std::vector<CDisasmSearch::MX_HIT> &_vHits, bool _bTruncated );

		/**
		 * Sets what was typed into Jump Anywhere (MX_TK_JUMP) and ranks the choices.
		 *
		 * \param _wsQuery What was typed.
		 **/
		void																SetQuery( const std::wstring &_wsQuery );

		/**
		 * Gets the selected row.
		 *
		 * \return Returns the row, or nullptr.
		 **/
		const MX_ROW *														SelectedRow() const;

		/**
		 * Sets a function called instead of going to a row when a row is chosen.
		 *
		 * \param _fActivated The function.
		 **/
		void																SetActivated( const std::function<void ( const MX_ROW & )> &_fActivated ) { m_fActivated = _fActivated; }

		/**
		 * Makes an edit box pass the keys that move through a list (Up, Down, Page Up, Page Down) to the table.
		 *
		 * \param _hEdit The edit box.
		 **/
		void																ForwardKeys( HWND _hEdit );

		/**
		 * Gives the keyboard focus to the filter box.
		 **/
		void																FocusFilter();

		/**
		 * Formats an address as hexadecimal digits, as many as the last address of its space needs.
		 *
		 * \param _ui64Address The address.
		 * \param _ui64Last The last address of the space.
		 * \return Returns the text.
		 **/
		static std::wstring													HexText( uint64_t _ui64Address, uint64_t _ui64Last );


	protected :
		// == Members.
		/** What the table lists. */
		uint8_t																m_ui8Kind = MX_TK_NAMES;
		/** The columns. */
		std::vector<MX_COLUMN>												m_vColumns;
		/** Every row. */
		std::vector<MX_ROW>													m_vRows;
		/** The indices of the rows shown, in order. */
		std::vector<size_t>													m_vShown;
		/** The filter box. */
		CWidget *															m_pwFilter = nullptr;
		/** The heading. */
		CSecureWString														m_swsHeading;
		/** The text under the heading. */
		CSecureWString														m_swsSummary;
		/** The text shown when nothing is listed. */
		CSecureWString														m_swsEmpty;
		/** What was typed into Jump Anywhere. */
		std::wstring														m_wsQuery;
		/** The column the rows are sorted by (SIZE_MAX for the order they were made in). */
		size_t																m_sSortColumn = SIZE_MAX;
		/** True to sort from the greatest. */
		bool																m_bSortDown = false;
		/** The first visible row (of m_vShown). */
		size_t																m_sTop = 0;
		/** The selected row (of m_vShown). */
		size_t																m_sSel = SIZE_MAX;
		/** The row under the mouse (of m_vShown). */
		size_t																m_sHot = SIZE_MAX;
		/** The revision of the document the rows were made from. */
		uint64_t															m_ui64Revision = 0;
		/** The space the rows were made from. */
		size_t																m_sSpace = SIZE_MAX;
		/** True once the rows were made. */
		bool																m_bBuilt = false;
		/** Called when a row is chosen (instead of going to the row). */
		std::function<void ( const MX_ROW & )>								m_fActivated;
		/** Edit boxes whose keys are passed to the table. */
		std::vector<HWND>													m_vForwarded;


		// == Functions.
		/**
		 * Sets the columns for the kind of table.
		 **/
		void																MakeColumns();

		/**
		 * Makes the rows of Names, Imports, Exports, Segments, Strings, or Jump Anywhere.
		 **/
		void																MakeRows();

		/**
		 * Filters and sorts the rows into m_vShown.
		 *
		 * \param _bKeepSelection If true, the selected row stays selected if it is still shown.
		 **/
		void																Arrange( bool _bKeepSelection );

		/**
		 * Gets the top of the column headers.
		 *
		 * \return Returns the top.
		 **/
		int																	HeaderTop() const;

		/**
		 * Gets the top of the rows.
		 *
		 * \return Returns the top.
		 **/
		int																	ListTop() const;

		/**
		 * Gets the height of a row.
		 *
		 * \return Returns the height.
		 **/
		static int															RowHeight();

		/**
		 * Gets the number of rows that fit.
		 *
		 * \return Returns the number of rows.
		 **/
		size_t																PageRows() const;

		/**
		 * Gets the left edges of the columns.
		 *
		 * \param _vX Receives the left edge of each column, then the right edge of the last.
		 **/
		void																ColumnEdges( std::vector<int> &_vX ) const;

		/**
		 * Gets the row at a point.
		 *
		 * \param _iY The vertical position.
		 * \return Returns the index in m_vShown, or SIZE_MAX.
		 **/
		size_t																RowAt( int _iY ) const;

		/**
		 * Selects a row and scrolls to it.
		 *
		 * \param _sRow The index in m_vShown.
		 **/
		void																Select( size_t _sRow );

		/**
		 * Goes to a row (or tells the owner it was chosen).
		 *
		 * \param _sRow The index in m_vShown.
		 **/
		void																ActivateRow( size_t _sRow );

		/**
		 * Copies the selected row (or every row shown) to the clipboard, with tabs between columns.
		 *
		 * \param _bAll True to copy every row shown.
		 **/
		void																CopyRows( bool _bAll );

		/**
		 * Updates the scroll bar.
		 **/
		void																UpdateScroll();

		/**
		 * Places the filter box.
		 **/
		void																LayOut();

		/**
		 * Compares two cells of a column for sorting.
		 *
		 * \param _rL The left row.
		 * \param _rR The right row.
		 * \param _sColumn The column.
		 * \return Returns a negative number, 0, or a positive number.
		 **/
		int																	CompareCells( const MX_ROW &_rL, const MX_ROW &_rR, size_t _sColumn ) const;

		/**
		 * Draws the table.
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
		 * Handles WM_CONTEXTMENU (the Patches pane).
		 *
		 * \param _pwControl The control.
		 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
		 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;

		/**
		 * Gets the keys the table handles.
		 *
		 * \param _wKey The key.
		 * \return Returns the keys.
		 **/
		virtual WORD														GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS | DLGC_WANTCHARS; }

		/**
		 * Passes the keys that move through a list from an edit box to the table.
		 *
		 * \param _hWnd The window.
		 * \param _uMsg The message.
		 * \param _wParam The first parameter.
		 * \param _lParam The second parameter.
		 * \param _uIdSubclass The subclass ID.
		 * \param _dwRefData The CDisasmTablePanel.
		 * \return Returns the result of the message.
		 **/
		static LRESULT CALLBACK												ForwardProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData );
	};

}	// namespace mx
