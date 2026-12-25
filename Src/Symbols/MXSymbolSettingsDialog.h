#pragma once

#include "../MXMhsX.h"
#include "../Layouts/MXSymbolSettingsLayout.h"
#include "MXSymbolManager.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CSymbolSettingsDialog
	 * \brief Edits the settings of the symbol service: search folders, the cache, servers, and loading behavior.
	 **/
	class CSymbolSettingsDialog : public lsw::CMainWindow {
	public :
		CSymbolSettingsDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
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
		/** The settings being edited. */
		CSymbolManager::MX_SETTINGS *									m_psSettings = nullptr;


		// == Functions.
		/**
		 * Gets the text of a child.
		 *
		 * \param _wId The child.
		 * \return Returns the text.
		 **/
		std::wstring													ChildText( WORD _wId );

		/**
		 * Sets the text of a child.
		 *
		 * \param _wId The child.
		 * \param _wsText The text.
		 **/
		void															SetChildText( WORD _wId, const std::wstring &_wsText );

		/**
		 * Splits text into trimmed, non-empty lines.
		 *
		 * \param _wsText The text.
		 * \return Returns the lines.
		 **/
		static std::vector<std::wstring>								Lines( const std::wstring &_wsText );

		/**
		 * Joins lines with CR LF.
		 *
		 * \param _vLines The lines.
		 * \return Returns the text.
		 **/
		static std::wstring												JoinLines( const std::vector<std::wstring> &_vLines );

		/**
		 * Determines whether a URL uses http or https.
		 *
		 * \param _wsUrl The URL.
		 * \return Returns true if the URL starts with http:// or https://.
		 **/
		static bool														IsHttpUrl( const std::wstring &_wsUrl );


	private :
		/** The parent class. */
		typedef lsw::CMainWindow										CParent;
	};

}	// namespace mx
