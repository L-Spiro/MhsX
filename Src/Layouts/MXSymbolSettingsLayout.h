#pragma once
#include "../MXMhsX.h"
#include "../Symbols/MXSymbolManager.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CSymbolSettingsLayout
	 * \brief The layout of the Symbol Settings dialog.
	 **/
	class CSymbolSettingsLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_SYMBOL_SETTINGS_IDS : WORD {
			MX_SSI_NONE,
			MX_SSI_DIALOG											= 7800,
			MX_SSI_GROUP_LOCAL,
			MX_SSI_LABEL_PATHS,
			MX_SSI_PATHS,
			MX_SSI_LABEL_CACHE,
			MX_SSI_CACHE,
			MX_SSI_GROUP_SERVERS,
			MX_SSI_MICROSOFT,
			MX_SSI_LABEL_SERVERS,
			MX_SSI_SERVERS,
			MX_SSI_LABEL_PRIVATE,
			MX_SSI_PRIVATE,
			MX_SSI_GROUP_BEHAVIOR,
			MX_SSI_AUTOLOAD,
			MX_SSI_OFFLINE,
			MX_SSI_LABEL_LIMIT,
			MX_SSI_LIMIT,
			MX_SSI_LABEL_TIMEOUT,
			MX_SSI_TIMEOUT,
			MX_SSI_LABEL_CHECKSUM,
			MX_SSI_CHECKSUM,
			MX_SSI_NOTE,
			MX_SSI_OK,
			MX_SSI_CANCEL,
		};


		// == Functions.
		/**
		 * Shows the Symbol Settings dialog.  Makes an in-memory copy of the layouts so it can decode strings.
		 *
		 * \param _pwParent The parent window.
		 * \param _psSettings The settings to edit; changed only if the user clicks OK.
		 * \return Returns TRUE if the user clicked OK.
		 **/
		static DWORD													CreateSymbolSettingsDialog( CWidget * _pwParent, CSymbolManager::MX_SETTINGS * _psSettings );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT										m_wlDialog[];
	};

}	// namespace mx
