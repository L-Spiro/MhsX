#pragma once

#include "../Layouts/MXDisasmJumpLayout.h"
#include "../MXMhsX.h"
#include "MXDisasmTablePanel.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

#include <string>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmJumpDialog
	 * \brief The Jump Anywhere dialog of the Disassembler window: as a name, part of a name, or an address is typed, the functions,
	 *	labels, imports, strings, and segments that match are ranked, and the one chosen is shown.
	 **/
	class CDisasmJumpDialog : public lsw::CMainWindow {
	public :
		CDisasmJumpDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Types.
		/** The data given to the dialog. */
		struct MX_DATA {
			CDisasmViewHost *												pdvhHost = nullptr;										/**< The window whose document is searched. */
			CDisasmTablePanel::MX_ROW										rChosen;												/**< Receives the choice. */
			std::wstring													wsTyped;												/**< Receives what was typed if nothing was chosen from the list. */
			bool															bChosen = false;										/**< Receives true if rChosen was chosen. */
		};


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _pdvhHost The window whose document is searched.
		 * \param _dData Receives the choice.
		 * \return Returns true if the user chose somewhere to go.
		 **/
		static bool															Show( CWidget * _pwParent, CDisasmViewHost * _pdvhHost, MX_DATA &_dData );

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

		/**
		 * Informs the dialog that a child was removed.
		 *
		 * \param _pwChild The child.
		 **/
		virtual void														ChildWasRemoved( const CWidget * _pwChild ) override;


	protected :
		// == Members.
		/** The data. */
		MX_DATA *															m_pdData = nullptr;
		/** The list of choices. */
		CDisasmTablePanel *													m_pdtpTable = nullptr;


		// == Functions.
		/**
		 * Goes to the selected choice, or to what was typed.
		 **/
		void																Accept();

		/**
		 * Closes the dialog with a choice.
		 *
		 * \param _rRow The choice.
		 **/
		void																Choose( const CDisasmTablePanel::MX_ROW &_rRow );


	private :
		/** The base class. */
		typedef lsw::CMainWindow											CParent;
	};

}	// namespace mx
