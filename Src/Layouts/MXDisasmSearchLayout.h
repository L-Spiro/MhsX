#pragma once

#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmSearchLayout
	 * \brief The layout of the Find dialog of the Disassembler window.
	 **/
	class CDisasmSearchLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_SEARCH_IDS : WORD {
			MX_SI_NONE,																				/**< No control. */
			MX_SI_DIALOG													= 8080,					/**< The dialog. */
			MX_SI_TEXT_LABEL,																		/**< The label of what to find. */
			MX_SI_TEXT,																				/**< What to find (with the recent searches). */
			MX_SI_KIND_LABEL,																		/**< The label of what kind of search it is. */
			MX_SI_KIND,																				/**< What kind of search it is. */
			MX_SI_HELP,																				/**< How to write what to find. */
			MX_SI_CASE,																				/**< Match case. */
			MX_SI_BACKWARD,																			/**< Search backward. */
			MX_SI_ALL,																				/**< List every match. */
			MX_SI_SPACES,																			/**< Search every address space. */
			MX_SI_ERROR,																			/**< What is wrong with what was typed. */
			MX_SI_OK,																				/**< Find. */
			MX_SI_CANCEL,																			/**< Cancel. */
		};


		// == Functions.
		/**
		 * Shows the dialog modally.
		 *
		 * \param _pwParent The parent.
		 * \param _ui64Data The data given to the dialog (a CDisasmSearchDialog::MX_DATA pointer).
		 * \return Returns TRUE if the user clicked Find.
		 **/
		static DWORD														CreateSearchDialog( CWidget * _pwParent, uint64_t _ui64Data );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT											m_wlDialog[];
	};

}	// namespace mx
