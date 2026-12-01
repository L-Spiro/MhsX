#pragma once
#include "../MXMhsX.h"
#include "../Layouts/MXFindStringsLayout.h"
#include "../Strings/MXStringDecoder.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * The Hex Editor's Find Strings dialog (Find -> Find Strings...).  Holds the Find Strings settings; Find closes it and the Hex
	 *	Editor searches.
	 **/
	class CFindStringsDialog : public lsw::CMainWindow {
	public :
		CFindStringsDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CFindStringsDialog();


		// == Functions.
		/**
		 * Handles WM_INITDIALOG.  Fills in the settings.
		 *
		 * \return Returns LSW_H_HANDLED (the focus is set here).
		 **/
		virtual LSW_HANDLED											InitDialog();

		/**
		 * Handles WM_CLOSE.  Closes the dialog as Cancel.
		 *
		 * \return Returns LSW_H_HANDLED.
		 **/
		virtual LSW_HANDLED											Close();

		/**
		 * Handles WM_COMMAND.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator; otherwise a control notification code.
		 * \param _wId The identifier for the command or control.
		 * \param _pwSrc The source control for control notifications; otherwise nullptr.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED											Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * Handles WM_COMMAND from a menu (Enter and Escape).
		 *
		 * \param _wId The menu command identifier.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED											MenuCommand( WORD _wId );


	protected :
		// == Members.
		/** The parameters. */
		CFindStringsLayout::MX_FIND_STRINGS_PARMS *					m_pfspParms;
		/** Whether the advanced options are shown. */
		bool														m_bAdvancedShown = true;
		/** How many pixels the dialog shrinks by when the advanced options are hidden. */
		INT															m_iAdvancedHeight = 0;


		// == Functions.
		/**
		 * Copies the settings from the controls to the parameters and checks them.
		 *
		 * \param _swsError Receives a description of the problem on failure.
		 * \return Returns true if the settings are valid.
		 **/
		bool														Gather( CSecureWString &_swsError );

		/**
		 * Shows or hides the advanced options, resizing the dialog.
		 *
		 * \param _bShow If true, the advanced options are shown.
		 **/
		void														ShowAdvanced( bool _bShow );

		/**
		 * Enables the controls that apply to the current settings.
		 **/
		void														UpdateControls();

		/**
		 * Determines whether a radio button or check box is checked.
		 *
		 * \param _wId The ID of the control.
		 * \return Returns true if the control exists and is checked.
		 **/
		bool														Checked( WORD _wId );

		/**
		 * Checks or unchecks a radio button or check box.
		 *
		 * \param _wId The ID of the control.
		 * \param _bCheck Whether to check it.
		 **/
		void														SetChecked( WORD _wId, bool _bCheck );

		/**
		 * Gets the rectangle of a control in the client coordinates of the dialog.
		 *
		 * \param _wId The ID of the control.
		 * \param _rRect Receives the rectangle.
		 * \return Returns true if the control exists.
		 **/
		bool														ControlRect( WORD _wId, RECT &_rRect );


	private :
		/** The parent object. */
		typedef lsw::CMainWindow									CParent;
	};

}	// namespace mx
