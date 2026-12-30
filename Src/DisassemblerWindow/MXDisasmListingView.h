#pragma once

#include "../MXMhsX.h"
#include "MXDisasmPanels.h"

#include <cstdint>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmListingView
	 * \brief The disassembly listing: a fast, line-based, custom-drawn view of the document with branch arrows, token highlighting,
	 *	and keyboard navigation in the style of IDA.
	 **/
	class CDisasmListingView : public CDisasmPanel {
	public :
		CDisasmListingView( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );


		// == Functions.
		/**
		 * Updates the view after the document changed.
		 **/
		void																Refresh();

		/**
		 * Moves the caret to an address.
		 *
		 * \param _ui64Address The address.
		 * \param _bCenter If true, the line is centered; otherwise the view scrolls only if needed.
		 * \return Returns true if the address is in the listing.
		 **/
		bool																SetCaretAddress( uint64_t _ui64Address, bool _bCenter );

		/**
		 * Gets the address of the caret.
		 *
		 * \return Returns the address of the line with the caret.
		 **/
		uint64_t															CaretAddress() const { return m_ui64Caret; }

		/**
		 * Gets the line with the caret.
		 *
		 * \return Returns the index of the line with the caret.
		 **/
		size_t																CaretLine() const { return m_sCaret; }

		/**
		 * Moves the caret to a line (without telling the host).
		 *
		 * \param _sLine The line.
		 * \return Returns true if the line exists.
		 **/
		bool																SetCaretLine( size_t _sLine );

		/**
		 * Determines whether the caret is on a line.
		 *
		 * \return Returns true if the listing has lines.
		 **/
		bool																HasCaret() const { return m_bHaveCaret; }

		/**
		 * Gets the address the line with the caret refers to.
		 *
		 * \param _ui64Target Receives the address.
		 * \return Returns true if the line refers to an address.
		 **/
		bool																CaretTarget( uint64_t &_ui64Target ) const;

		/**
		 * Sets what is shown.
		 *
		 * \param _bBytes True to show the bytes column.
		 * \param _bArrows True to show branch arrows.
		 * \param _bStack True to show the height of the stack.
		 **/
		void																SetOptions( bool _bBytes, bool _bArrows, bool _bStack );

		/**
		 * Gets the selected lines as text.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString														SelectedText() const;

		/**
		 * Gets the addresses the selected lines cover, from the first byte of the first line to the end of the last.
		 *
		 * \param _ui64First Receives the first address.
		 * \param _ui64End Receives one past the last address.
		 * \return Returns true if the selection covers at least one byte.
		 **/
		bool																SelectedSpan( uint64_t &_ui64First, uint64_t &_ui64End ) const;

		/**
		 * Gets lines as text.
		 *
		 * \param _sFirst The first line.
		 * \param _sLast The last line (inclusive).
		 * \return Returns the text.
		 **/
		CSecureWString														LinesText( size_t _sFirst, size_t _sLast ) const;

		/**
		 * Gets the name of the function that holds the caret.
		 *
		 * \return Returns the name, or an empty string.
		 **/
		CSecureWString														CaretFunction() const;

		/**
		 * Gets the addresses of the first and last visible lines.
		 *
		 * \param _ui64First Receives the address of the first visible line.
		 * \param _ui64Last Receives the address of the last byte of the last visible line.
		 * \return Returns true if any line is visible.
		 **/
		bool																VisibleRange( uint64_t &_ui64First, uint64_t &_ui64Last ) const;

		/**
		 * Moves the caret to the next or previous line that uses the highlighted word, wrapping around at the end.
		 *
		 * \param _bNext True for the next line, false for the previous line.
		 * \return Returns true if a line was found.
		 **/
		bool																FindHighlight( bool _bNext );

		/**
		 * Determines whether a line uses the highlighted word.
		 *
		 * \param _sLine The line.
		 * \return Returns true if the line uses the highlighted word.
		 **/
		bool																LineUsesHighlight( size_t _sLine ) const;


	protected :
		// == Types.
		/** The horizontal positions of the columns. */
		struct MX_COLUMNS {
			int																iGutter = 0;											/**< The right of the arrow gutter. */
			int																iAddress = 0;											/**< The address. */
			int																iStack = 0;												/**< The height of the stack. */
			int																iBytes = 0;												/**< The bytes. */
			int																iMnemonic = 0;											/**< The mnemonic. */
			int																iOperands = 0;											/**< The operands. */
			int																iComment = 0;											/**< The comment. */
		};

		/** A branch arrow. */
		struct MX_ARROW {
			size_t															sFrom = 0;												/**< The line of the branch. */
			size_t															sTo = 0;												/**< The line of the target. */
			int																iLane = 0;												/**< The lane (0 is nearest the text). */
			bool															bConditional = false;									/**< True for conditional branches. */
		};


		// == Members.
		/** The first visible line. */
		size_t																m_sTop = 0;
		/** The line with the caret. */
		size_t																m_sCaret = 0;
		/** The other end of the selection. */
		size_t																m_sAnchor = 0;
		/** The address of the caret. */
		uint64_t															m_ui64Caret = 0;
		/** True if the caret is on a line. */
		bool																m_bHaveCaret = false;
		/** The revision of the document the view shows. */
		uint64_t															m_ui64Revision = 0;
		/** The line under the mouse. */
		size_t																m_sHot = SIZE_MAX;
		/** True to show bytes. */
		bool																m_bBytes = true;
		/** True to show branch arrows. */
		bool																m_bArrows = true;
		/** True to show the height of the stack. */
		bool																m_bStack = true;
		/** The width of a character of the monospaced font. */
		int																	m_iCharW = 0;
		/** Header texts (Disassembly, Address, Bytes, Instruction, Comment, Stack). */
		CSecureWString														m_swsHeader[6];
		/** The empty-state texts. */
		CSecureWString														m_swsEmpty[2];
		/** The arrows of the visible lines. */
		std::vector<MX_ARROW>												m_vArrows;


		// == Functions.
		/**
		 * Gets the height of a line.
		 *
		 * \return Returns the height.
		 **/
		static int															LineHeight();

		/**
		 * Gets the height of the header.
		 *
		 * \return Returns the height.
		 **/
		static int															HeaderHeight();

		/**
		 * Gets the number of lines that fit.
		 *
		 * \return Returns the number of whole lines that fit.
		 **/
		size_t																PageLines() const;

		/**
		 * Gets the number of lines of the document.
		 *
		 * \return Returns the number of lines.
		 **/
		size_t																TotalLines() const;

		/**
		 * Gets the line at a vertical position.
		 *
		 * \param _iY The vertical position.
		 * \return Returns the index of the line, or SIZE_MAX.
		 **/
		size_t																LineAt( int _iY ) const;

		/**
		 * Computes the columns.
		 *
		 * \return Returns the columns.
		 **/
		MX_COLUMNS															Columns();

		/**
		 * Moves the caret to a line.
		 *
		 * \param _sLine The line.
		 * \param _bExtend If true, the selection is extended.
		 * \param _bNotify If true, the host is told.
		 **/
		void																MoveCaret( size_t _sLine, bool _bExtend, bool _bNotify );

		/**
		 * Scrolls so that a line is visible.
		 *
		 * \param _sLine The line.
		 * \param _bCenter If true, the line is centered.
		 **/
		void																EnsureVisible( size_t _sLine, bool _bCenter );

		/**
		 * Scrolls.
		 *
		 * \param _sTop The new first visible line.
		 **/
		void																ScrollTo( size_t _sTop );

		/**
		 * Updates the scroll bar.
		 **/
		void																UpdateScroll();

		/**
		 * Finds the arrows of the visible lines.
		 *
		 * \param _sLast One past the last visible line.
		 **/
		void																BuildArrows( size_t _sLast );

		/**
		 * Draws the arrows.
		 *
		 * \param _hDc The device context.
		 * \param _cCols The columns.
		 * \param _iTop The top of the first visible line.
		 * \param _iBottom The bottom of the list.
		 **/
		void																DrawArrows( HDC _hDc, const MX_COLUMNS &_cCols, int _iTop, int _iBottom ) const;

		/**
		 * Gets the word (token) at a point.
		 *
		 * \param _iX The horizontal position.
		 * \param _sLine The line.
		 * \param _ui8Kind Receives the MX_DIS_TOKEN_KIND of the word.
		 * \return Returns the word, or an empty string.
		 **/
		std::wstring														WordAt( int _iX, size_t _sLine, uint8_t &_ui8Kind );

		/**
		 * Determines whether a character can be part of a name.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for letters, digits, _, ., @, $, and ?.
		 **/
		static bool															NameChar( wchar_t _wcChar );

		/**
		 * Shows the context menu.
		 *
		 * \param _iX The horizontal position in screen coordinates.
		 * \param _iY The vertical position in screen coordinates.
		 **/
		void																ShowMenu( int _iX, int _iY );

		/**
		 * Draws the view.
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
		 * Gets the keys the view handles.
		 *
		 * \param _wKey The key.
		 * \return Returns the keys.
		 **/
		virtual WORD														GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS | DLGC_WANTCHARS; }
	};

}	// namespace mx
