#pragma once

#include "../Disassembler/MXDisasmSearch.h"
#include "../Layouts/MXDisasmSearchLayout.h"
#include "../MXMhsX.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmSearchDialog
	 * \brief The Find dialog of the Disassembler window: byte patterns, text in any encoding, and the text of the listing.
	 **/
	class CDisasmSearchDialog : public lsw::CMainWindow {
	public :
		CDisasmSearchDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Types.
		/** The data given to the dialog. */
		struct MX_DATA {
			CDisasmSearch::MX_QUERY *										pqQuery = nullptr;										/**< The search, changed only if the user clicks Find. */
			const std::vector<std::wstring> *								pvHistory = nullptr;									/**< Recent searches, the most recent first. */
			bool															bManySpaces = false;									/**< True if there is more than one address space. */
		};


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _qQuery The search to show; changed only if the user clicks Find.
		 * \param _vHistory Recent searches, the most recent first.
		 * \param _bManySpaces True if there is more than one address space.
		 * \return Returns true if the user clicked Find.
		 **/
		static bool															Show( CWidget * _pwParent, CDisasmSearch::MX_QUERY &_qQuery, const std::vector<std::wstring> &_vHistory, bool _bManySpaces );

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
		MX_DATA *															m_pdData = nullptr;


		// == Functions.
		/**
		 * Reads the search from the controls.
		 *
		 * \param _qQuery Receives the search.
		 **/
		void																ReadQuery( CDisasmSearch::MX_QUERY &_qQuery );

		/**
		 * Shows how to write what to find, and enables the options that apply.
		 **/
		void																UpdateControls();

		/**
		 * Checks the search and closes the dialog, or shows what is wrong.
		 **/
		void																Accept();


	private :
		/** The base class. */
		typedef lsw::CMainWindow											CParent;
	};

}	// namespace mx
