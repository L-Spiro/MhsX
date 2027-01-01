#pragma once

#include "../Layouts/MXEmulationDisasmLayout.h"
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CEmulationDisasmDialog
	 * \brief Asks whether to open the Disassembler when Emulation View starts on a large system, and whether to remember the answer
	 *	for the system or for every system.  Checking "Don't ask again." greys out "Don't ask again for this system.".
	 **/
	class CEmulationDisasmDialog : public lsw::CMainWindow {
	public :
		CEmulationDisasmDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Types.
		/** The data given to the dialog. */
		struct MX_DATA {
			CSecureWString													swsMessage;												/**< The explanation shown. */
			bool															bOpen = false;											/**< Receives true if the Disassembler should be opened. */
			bool															bRememberSystem = false;								/**< Receives true if the answer is remembered for the system. */
			bool															bRememberAll = false;									/**< Receives true if the answer is remembered for every system. */
		};


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _dData The explanation, and receives the answer.  Closing the dialog without a button answers "Not Now" and
		 *	remembers nothing.
		 * \return Returns true if the Disassembler should be opened.
		 **/
		static bool															Show( CWidget * _pwParent, MX_DATA &_dData );

		/**
		 * Handles WM_INITDIALOG.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													InitDialog() override;

		/**
		 * Handles WM_CLOSE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Close() override;

		/**
		 * Handles WM_COMMAND.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The command.
		 * \param _pwSrc The control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles IDOK and IDCANCEL.
		 *
		 * \param _wId The command.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MenuCommand( WORD _wId ) override;


	protected :
		// == Members.
		/** The data. */
		MX_DATA *															m_pdData;


		// == Functions.
		/**
		 * Closes the dialog with an answer.
		 *
		 * \param _bOpen True to open the Disassembler.
		 **/
		void																Answer( bool _bOpen );

		/**
		 * Greys out "Don't ask again for this system." while "Don't ask again." is checked.
		 **/
		void																UpdateChecks();


	private :
		/** The parent class. */
		typedef lsw::CMainWindow											CParent;
	};

}	// namespace mx
