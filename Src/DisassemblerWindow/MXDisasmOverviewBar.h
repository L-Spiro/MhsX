#pragma once

#include "../MXMhsX.h"
#include "MXDisasmPanels.h"

#include <cstdint>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmOverviewBar
	 * \brief A colored strip across the Disassembler window that shows the whole space being viewed at once: functions, other code,
	 *	data, strings, code pointers, unexplored bytes, and unreadable bytes, with the part the listing shows and the caret marked.
	 *	Clicking or dragging in the strip goes there.
	 **/
	class CDisasmOverviewBar : public CDisasmPanel {
	public :
		CDisasmOverviewBar( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent );


		// == Functions.
		/**
		 * Gets the height of the strip.
		 *
		 * \return Returns the height.
		 **/
		static int															PreferredHeight();

		/**
		 * Gets the color of an overview class.
		 *
		 * \param _ui8Class The CDisasmDocument::MX_OVERVIEW_CLASSES value.
		 * \return Returns the color.
		 **/
		static COLORREF														ClassColor( uint8_t _ui8Class );

		/**
		 * Redraws the strip, summarizing the document again if it changed.
		 **/
		void																Update();


	protected :
		// == Members.
		/** The class of each column. */
		std::vector<uint8_t>												m_vClasses;
		/** The first address summarized. */
		uint64_t															m_ui64First = 0;
		/** The number of addresses summarized. */
		uint64_t															m_ui64Size = 0;
		/** The revision of the document that was summarized. */
		uint64_t															m_ui64Revision = 0;
		/** The space that was summarized. */
		size_t																m_sSpace = SIZE_MAX;
		/** The width that was summarized. */
		int																	m_iWidth = 0;
		/** True while the mouse button is held in the strip. */
		bool																m_bDragging = false;
		/** True while the status bar describes the address under the mouse. */
		bool																m_bHoverText = false;
		/** The names of the classes. */
		CSecureWString														m_swsClasses[CDisasmDocument::MX_OC_TOTAL];


		// == Functions.
		/**
		 * Gets the rectangle of the strip.
		 *
		 * \return Returns the rectangle.
		 **/
		LSW_RECT															StripRect() const;

		/**
		 * Summarizes the document again if it changed or the strip changed width.
		 **/
		void																Summarize();

		/**
		 * Gets the address at a horizontal position.
		 *
		 * \param _iX The horizontal position.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the strip shows addresses.
		 **/
		bool																AddressAt( int _iX, uint64_t &_ui64Address ) const;

		/**
		 * Gets the horizontal position of an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the position.
		 **/
		int																	XOf( uint64_t _ui64Address ) const;

		/**
		 * Describes the address under the mouse in the status bar.
		 *
		 * \param _iX The horizontal position of the mouse.
		 **/
		void																Describe( int _iX );

		/**
		 * Draws the strip.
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
		 * Handles WM_LBUTTONDOWN.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * Handles WM_LBUTTONUP.
		 *
		 * \param _dwVirtKeys The keys.
		 * \param _pCursorPos The cursor.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													LButtonUp( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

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
		 * \param _pwNewCaptureOwner The window that gets the capture.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													CaptureChanged( CWidget * _pwNewCaptureOwner ) override;
	};

}	// namespace mx
