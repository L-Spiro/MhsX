#pragma once

#include "../Disassembler/MXDisasmEnums.h"
#include "../Layouts/MXDisasmEnumLayout.h"
#include "../MXMhsX.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmEnumDialog
	 * \brief The Enumerations dialog of the Disassembler window: the enumerations operands can be shown with, written as C.
	 **/
	class CDisasmEnumDialog : public lsw::CMainWindow {
	public :
		CDisasmEnumDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Types.
		/** The data given to the dialog. */
		struct MX_DATA {
			std::vector<CDisasmEnums::MX_ENUM> *							pvEnums = nullptr;										/**< The enumerations to edit. */
		};


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _vEnums The enumerations to edit; changed only if the user clicks OK.
		 * \return Returns true if the user clicked OK.
		 **/
		static bool															Show( CWidget * _pwParent, std::vector<CDisasmEnums::MX_ENUM> &_vEnums );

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
		 * Parses the text and closes the dialog, or shows the first error.
		 **/
		void																Accept();


	private :
		typedef lsw::CMainWindow											CParent;
	};

}	// namespace mx
