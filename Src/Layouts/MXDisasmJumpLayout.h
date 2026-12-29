#pragma once

#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmJumpLayout
	 * \brief The layout of the Jump Anywhere dialog of the Disassembler window.
	 **/
	class CDisasmJumpLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_JUMP_IDS : WORD {
			MX_JI_NONE,																				/**< No control. */
			MX_JI_DIALOG													= 8120,					/**< The dialog. */
			MX_JI_HELP,																				/**< The explanation above the text. */
			MX_JI_TEXT,																				/**< What to find. */
			MX_JI_LIST,																				/**< Where the list of choices goes. */
			MX_JI_TABLE,																			/**< The list of choices. */
			MX_JI_OK,																				/**< Go. */
			MX_JI_CANCEL,																			/**< Cancel. */
		};


		// == Functions.
		/**
		 * Shows the dialog modally.
		 *
		 * \param _pwParent The parent.
		 * \param _ui64Data The data given to the dialog (a CDisasmJumpDialog::MX_DATA pointer).
		 * \return Returns TRUE if the user chose somewhere to go.
		 **/
		static DWORD														CreateJumpDialog( CWidget * _pwParent, uint64_t _ui64Data );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT											m_wlDialog[];
	};

}	// namespace mx
