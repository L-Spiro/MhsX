#pragma once

#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CEmulationDisasmLayout
	 * \brief The layout of the dialog that asks whether to open the Disassembler when Emulation View starts on a large system.
	 **/
	class CEmulationDisasmLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_EMULATION_DISASM_IDS : WORD {
			MX_EDI_NONE,																			/**< No control. */
			MX_EDI_DIALOG													= 8200,					/**< The dialog. */
			MX_EDI_MESSAGE,																			/**< The explanation. */
			MX_EDI_SYSTEM,																			/**< Don't ask again for this system. */
			MX_EDI_ALL,																				/**< Don't ask again. */
			MX_EDI_OPEN,																			/**< Open the Disassembler. */
			MX_EDI_NOT_NOW,																			/**< Do not open it. */
		};


		// == Functions.
		/**
		 * Shows the dialog modally.
		 *
		 * \param _pwParent The parent.
		 * \param _ui64Data The data given to the dialog (a CEmulationDisasmDialog::MX_DATA pointer).
		 * \return Returns TRUE if the user answered (with either button).
		 **/
		static DWORD														CreateEmulationDisasmDialog( CWidget * _pwParent, uint64_t _ui64Data );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT											m_wlDialog[];
	};

}	// namespace mx
