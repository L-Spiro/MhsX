#pragma once

#include "../Layouts/MXEntropyExportLayout.h"
#include "../MXMhsX.h"
#include "MXPeEntropy.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CPeEntropyExportDialog
	 * \brief Chooses the format, contents, and range of an entropy export.
	 **/
	class CPeEntropyExportDialog : public lsw::CMainWindow {
	public :
		CPeEntropyExportDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _eExport The options to edit; changed only if the user clicks OK.
		 * \return Returns true if the user clicked OK.
		 **/
		static bool														Show( CWidget * _pwParent, CPeEntropy::MX_EXPORT &_eExport );

		/**
		 * Handles WM_INITDIALOG.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED												InitDialog() override;

		/**
		 * Handles WM_CLOSE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED												Close() override;

		/**
		 * Handles WM_COMMAND.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The control or command.
		 * \param _pwSrc The source control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED												Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles WM_COMMAND from a menu or accelerator.
		 *
		 * \param _wId The command.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED												MenuCommand( WORD _wId ) override;


	protected :
		// == Members.
		/** The options being edited. */
		CPeEntropy::MX_EXPORT *											m_peExport = nullptr;


		// == Functions.
		/**
		 * Enables the Include check boxes for text formats only.
		 **/
		void															UpdateIncludes();

		/**
		 * Gets the selection of a combo box.
		 *
		 * \param _wId The combo box.
		 * \param _ui32Max The largest valid selection.
		 * \return Returns the selection, or 0.
		 **/
		uint32_t														ComboSel( WORD _wId, uint32_t _ui32Max );


	private :
		/** The parent class. */
		typedef lsw::CMainWindow										CParent;
	};

}	// namespace mx
