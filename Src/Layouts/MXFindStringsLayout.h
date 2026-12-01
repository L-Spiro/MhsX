#pragma once
#include "../MXMhsX.h"
#include "../HexEditor/MXFindStrings.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * The layout of the Hex Editor's Find Strings dialog (Find -> Find Strings...).
	 **/
	class CFindStringsLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_FIND_STRINGS_IDS {
			MX_FSI_NONE,
			MX_FSI_DIALOG						= 7000,
			MX_FSI_TARGET_GROUP,
			MX_FSI_MIN_LABEL,
			MX_FSI_MIN_EDIT,
			MX_FSI_MIN_UPDOWN,
			MX_FSI_TYPE_LABEL,
			MX_FSI_TYPE_COMBO,
			MX_FSI_RANGE_GROUP,
			MX_FSI_ENTIRE,
			MX_FSI_SELECTION,
			MX_FSI_ADVANCED_TOGGLE,
			MX_FSI_ADVANCED_LABEL,
			MX_FSI_ADVANCED_LINE,
			MX_FSI_REQUIRE_NULL,
			MX_FSI_MATCH_GROUP,
			MX_FSI_LETTERS,
			MX_FSI_NUMBERS,
			MX_FSI_UNDERSCORES,
			MX_FSI_SYMBOLS,
			MX_FSI_CUSTOM,
			MX_FSI_INTL_LETTERS,
			MX_FSI_INTL_NUMBERS,
			MX_FSI_SPACES,
			MX_FSI_LINEFEEDS,
			MX_FSI_CUSTOM_EDIT,
			MX_FSI_FIND,
			MX_FSI_CANCEL,
		};


		// == Types.
		/** Parameters passed to the dialog. */
		struct MX_FIND_STRINGS_PARMS {
			CFindStrings::MX_PARMS *			ppParms = nullptr;				/**< In/out: the settings. */
			bool								bHasSelection = false;			/**< Whether there is a selection (for the Selection range). */
		};


		// == Functions.
		/**
		 * Shows the Find Strings dialog.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
		 *
		 * \param _pwParent The parent window.
		 * \param _fspParms The settings.
		 * \return Returns TRUE if Find was pressed (the settings are then valid).
		 **/
		static DWORD							CreateFindStringsDialog( CWidget * _pwParent, MX_FIND_STRINGS_PARMS &_fspParms );


	protected :
		// == Members.
		/** The layout of the Find Strings dialog. */
		static LSW_WIDGET_LAYOUT				m_wlFindStringsDialog[];
	};

}	// namespace mx
