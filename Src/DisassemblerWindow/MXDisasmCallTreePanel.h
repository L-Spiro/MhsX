#pragma once

#include "../MXMhsX.h"
#include "MXDisasmPanels.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmCallTreePanel
	 * \brief The Callers and Callees pane: the function that holds the caret, with the tree of the functions that call it (and
	 *	that call those, and so on) and the tree of the functions it calls.  Branches open as they are expanded; recursion is marked
	 *	and not followed.
	 **/
	class CDisasmCallTreePanel : public CDisasmPanel {
	public :
		CDisasmCallTreePanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );


		// == Enumerations.
		/** Limits. */
		enum MX_CALL_TREE_LIMITS : uint32_t {
			MX_CTL_MAX_DEPTH												= 40,					/**< The deepest a branch can be expanded. */
			MX_CTL_MAX_ROWS													= 50000,				/**< The most rows. */
			MX_CTL_EXPAND_ALL												= 2000,					/**< The most rows Expand All adds. */
		};

		/** Commands of the context menu. */
		enum MX_CALL_TREE_COMMANDS : UINT {
			MX_CTC_GO														= 1,					/**< Go to the function. */
			MX_CTC_GO_CALL,																			/**< Go to the call. */
			MX_CTC_ROOT,																			/**< Show the function as the root. */
			MX_CTC_EXPAND_ALL,																		/**< Expand everything below the row. */
			MX_CTC_COLLAPSE_ALL,																	/**< Collapse every row. */
		};


		// == Functions.
		/**
		 * Shows the callers and callees of the function that holds the caret.
		 *
		 * \param _ui64Address The address of the caret.
		 * \param _bValid False if there is no caret.
		 **/
		void																ShowCaret( uint64_t _ui64Address, bool _bValid );


	protected :
		// == Types.
		/** A row. */
		struct MX_ITEM {
			std::wstring													wsName;													/**< The name of the function (or the text of a heading). */
			uint64_t														ui64Address = 0;										/**< The address of the function. */
			uint64_t														ui64Site = 0;											/**< The first place that makes the call. */
			uint32_t														ui32Node = 0;											/**< The node of the call graph. */
			uint32_t														ui32Count = 0;											/**< The number of places that make the call (or the number of children of a heading). */
			uint16_t														ui16Depth = 0;											/**< The depth (0 for headings). */
			uint8_t															ui8Kind = 0;											/**< CDisasmCallGraph::MX_CALL_KINDS. */
			bool															bCallers = false;										/**< True for the callers tree, false for the callees tree. */
			bool															bHeading = false;										/**< True for the heading of a tree. */
			bool															bExpanded = false;										/**< True if the children are shown. */
			bool															bExpandable = false;									/**< True if the row has children that can be shown. */
			bool															bCycle = false;											/**< True if the function is already an ancestor (recursion). */
			bool															bFunction = true;										/**< True for a function, false for an outside address. */
		};


		// == Members.
		/** The rows. */
		std::vector<MX_ITEM>												m_vItems;
		/** The root node, or UINT32_MAX. */
		uint32_t															m_ui32Root = UINT32_MAX;
		/** The address of the root function. */
		uint64_t															m_ui64Root = 0;
		/** The name of the root function. */
		std::wstring														m_wsRoot;
		/** The revision of the document the rows were made from. */
		uint64_t															m_ui64Revision = 0;
		/** The first visible row. */
		size_t																m_sTop = 0;
		/** The selected row. */
		size_t																m_sSel = SIZE_MAX;
		/** The row under the mouse. */
		size_t																m_sHot = SIZE_MAX;
		/** True while the pane moves the caret itself (so that the tree keeps its root). */
		bool																m_bNavigating = false;
		/** Words (called by, calls, empty states, tail call, through pointer). */
		CSecureWString														m_swsWords[7];


		// == Functions.
		/**
		 * Makes the rows for a root.
		 *
		 * \param _ui32Root The root node, or UINT32_MAX.
		 **/
		void																SetRoot( uint32_t _ui32Root );

		/**
		 * Makes a row for a call.
		 *
		 * \param _cCall The call.
		 * \param _ui16Depth The depth.
		 * \param _bCallers True for the callers tree.
		 * \param _bCycle True if the function is an ancestor.
		 * \return Returns the row.
		 **/
		MX_ITEM																MakeItem( const CDisasmCallGraph::MX_CALL &_cCall, uint16_t _ui16Depth, bool _bCallers, bool _bCycle ) const;

		/**
		 * Shows the children of a row.
		 *
		 * \param _sItem The row.
		 * \return Returns the number of rows added.
		 **/
		size_t																Expand( size_t _sItem );

		/**
		 * Hides the children of a row.
		 *
		 * \param _sItem The row.
		 **/
		void																Collapse( size_t _sItem );

		/**
		 * Expands every row below a row (up to MX_CTL_EXPAND_ALL new rows).
		 *
		 * \param _sItem The row.
		 **/
		void																ExpandAll( size_t _sItem );

		/**
		 * Gets the parent of a row.
		 *
		 * \param _sItem The row.
		 * \return Returns the parent, or SIZE_MAX.
		 **/
		size_t																Parent( size_t _sItem ) const;

		/**
		 * Goes to the function of a row, or to the call.
		 *
		 * \param _sItem The row.
		 * \param _bCall True to go to the place that makes the call.
		 **/
		void																GoToItem( size_t _sItem, bool _bCall );

		/**
		 * Gets the height of a row.
		 *
		 * \return Returns the height.
		 **/
		static int															RowHeight();

		/**
		 * Gets the top of the rows.
		 *
		 * \return Returns the top.
		 **/
		static int															ListTop();

		/**
		 * Gets the number of rows that fit.
		 *
		 * \return Returns the number of rows.
		 **/
		size_t																PageRows() const;

		/**
		 * Gets the row at a point.
		 *
		 * \param _iY The vertical position.
		 * \return Returns the row, or SIZE_MAX.
		 **/
		size_t																RowAt( int _iY ) const;

		/**
		 * Gets the left of the expander of a row.
		 *
		 * \param _sItem The row.
		 * \return Returns the position.
		 **/
		int																	ExpanderX( size_t _sItem ) const;

		/**
		 * Selects a row and scrolls to it.
		 *
		 * \param _sItem The row.
		 **/
		void																Select( size_t _sItem );

		/**
		 * Updates the scroll bar.
		 **/
		void																UpdateScroll();

		/**
		 * Draws the pane.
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
		 * Handles WM_CONTEXTMENU.
		 *
		 * \param _pwControl The control.
		 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
		 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) override;

		/**
		 * Gets the keys the pane handles.
		 *
		 * \param _wKey The key.
		 * \return Returns the keys.
		 **/
		virtual WORD														GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
