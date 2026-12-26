#pragma once

#include "../MXMhsX.h"
#include "../Layouts/MXValidationExportLayout.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CPeValidationExportDialog
	 * \brief Previews, copies, and saves validation reports in plain text, CSV, or JSON.
	 **/
	class CPeValidationExportDialog : public lsw::CMainWindow {
	public :
		CPeValidationExportDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _veExport The state of the dialog; the format and Include choice are updated when the dialog closes.
		 * \return Returns true if a report was saved.
		 **/
		static bool														Show( CWidget * _pwParent, MX_VALIDATION_EXPORT_STATE &_veExport );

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
		/** The state of the dialog. */
		MX_VALIDATION_EXPORT_STATE *											m_pveExport = nullptr;
		/** The report shown in the preview. */
		std::wstring													m_wsReport;


		// == Functions.
		/**
		 * Rebuilds the report and the preview.
		 **/
		void															UpdatePreview();

		/**
		 * Reads the format and Include choice into the state.
		 **/
		void															ReadChoices();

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
