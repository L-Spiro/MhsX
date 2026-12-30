#pragma once

#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmAssembleLayout
	 * \brief The layout of the Assemble dialog of the Disassembler window.
	 **/
	class CDisasmAssembleLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_ASSEMBLE_IDS : WORD {
			MX_AI_NONE,																				/**< No control. */
			MX_AI_DIALOG													= 8160,					/**< The dialog. */
			MX_AI_WHERE,																			/**< Where the change goes. */
			MX_AI_CURRENT,																			/**< What is there now. */
			MX_AI_MODE_ASM,																			/**< Write an instruction. */
			MX_AI_MODE_BYTES,																		/**< Write bytes. */
			MX_AI_TEXT,																				/**< The instruction or bytes (with the recent ones). */
			MX_AI_RESULT,																			/**< The bytes made, or what is wrong. */
			MX_AI_ENCODING_LABEL,																	/**< The label of the encodings. */
			MX_AI_ENCODINGS,																		/**< The encodings to choose from. */
			MX_AI_FILL,																				/**< Fill the rest of the last instruction replaced with NOPs. */
			MX_AI_KEEP,																				/**< Keep the dialog open and go on to the next instruction. */
			MX_AI_WARNING,																			/**< Warnings about the change. */
			MX_AI_HELP,																				/**< How to write numbers. */
			MX_AI_OK,																				/**< Assemble. */
			MX_AI_CANCEL,																			/**< Close. */
		};


		// == Functions.
		/**
		 * Shows the dialog modally.
		 *
		 * \param _pwParent The parent.
		 * \param _ui64Data The data given to the dialog (a CDisasmAssembleDialog::MX_DATA pointer).
		 * \return Returns TRUE if at least one change was made.
		 **/
		static DWORD														CreateAssembleDialog( CWidget * _pwParent, uint64_t _ui64Data );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT											m_wlDialog[];
	};

}	// namespace mx
