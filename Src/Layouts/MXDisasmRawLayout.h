#pragma once
#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmRawLayout
	 * \brief The layout of The Codefather's Open Raw Binary dialog.
	 **/
	class CDisasmRawLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_RAW_BINARY_IDS : WORD {
			MX_RBI_NONE,																			/**< No control. */
			MX_RBI_DIALOG													= 8000,					/**< The dialog. */
			MX_RBI_FILE,																			/**< The name and size of the file. */
			MX_RBI_GROUP_ISA,																		/**< The Instruction Set group. */
			MX_RBI_ISA,																				/**< The instruction set. */
			MX_RBI_GROUP_PLACE,																		/**< The Placement group. */
			MX_RBI_BASE_LABEL,																		/**< The label of the load address. */
			MX_RBI_BASE,																			/**< The load address. */
			MX_RBI_OFFSET_LABEL,																	/**< The label of the file offset. */
			MX_RBI_OFFSET,																			/**< The file offset. */
			MX_RBI_LENGTH_LABEL,																	/**< The label of the length. */
			MX_RBI_LENGTH,																			/**< The length. */
			MX_RBI_ENTRY_LABEL,																		/**< The label of the entry point. */
			MX_RBI_ENTRY,																			/**< The entry point. */
			MX_RBI_NOTE,																			/**< The note under the placement. */
			MX_RBI_OK,																				/**< OK. */
			MX_RBI_CANCEL,																			/**< Cancel. */
		};


		// == Functions.
		/**
		 * Shows the Open Raw Binary dialog.  Makes an in-memory copy of the layouts so it can decode strings.
		 *
		 * \param _pwParent The parent window.
		 * \param _ui64Data The data given to the dialog (a CDisasmRawDialog::MX_DATA pointer).
		 * \return Returns TRUE if the user clicked OK.
		 **/
		static DWORD														CreateRawDialog( CWidget * _pwParent, uint64_t _ui64Data );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT											m_wlDialog[];
	};

}	// namespace mx
