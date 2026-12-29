#pragma once

#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmEnumLayout
	 * \brief The layout of the Enumerations dialog of the Disassembler window.
	 **/
	class CDisasmEnumLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_ENUM_IDS : WORD {
			MX_EI_NONE,																				/**< No control. */
			MX_EI_DIALOG													= 8040,					/**< The dialog. */
			MX_EI_HELP,																				/**< The explanation above the text. */
			MX_EI_TEXT,																				/**< The text of the enumerations. */
			MX_EI_ERROR,																			/**< The error under the text. */
			MX_EI_OK,																				/**< OK. */
			MX_EI_CANCEL,																			/**< Cancel. */
		};


		// == Functions.
		/**
		 * Shows the dialog modally.
		 *
		 * \param _pwParent The parent.
		 * \param _ui64Data The data given to the dialog (a CDisasmEnumDialog::MX_DATA pointer).
		 * \return Returns TRUE if the user clicked OK.
		 **/
		static DWORD														CreateEnumDialog( CWidget * _pwParent, uint64_t _ui64Data );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT											m_wlDialog[];
	};

}	// namespace mx
