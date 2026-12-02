#pragma once
#include "../MXMhsX.h"
#include "../HexEditor/MXBookmarks.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * The layout of the Add/Edit Bookmark dialog (Find -> Add/Edit Bookmark...), which sets the name, type, array size, color,
	 *	and byte order of a bookmark.
	 **/
	class CBookmarkLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_BOOKMARK_IDS {
			MX_BI_NONE,
			MX_BI_DIALOG						= 7300,
			MX_BI_NAME_LABEL,
			MX_BI_NAME_EDIT,
			MX_BI_TYPE_LABEL,
			MX_BI_TYPE_COMBO,
			MX_BI_ARRAY_LABEL,
			MX_BI_ARRAY_COMBO,
			MX_BI_ADVANCED_GROUP,
			MX_BI_MOVE_CHECK,
			MX_BI_CUSTOM_COLOR_CHECK,
			MX_BI_FORE_LABEL,
			MX_BI_FORE_COLOR,
			MX_BI_BACK_LABEL,
			MX_BI_BACK_COLOR,
			MX_BI_LITTLE_RADIO,
			MX_BI_BIG_RADIO,
			MX_BI_START_LABEL,
			MX_BI_START_VALUE,
			MX_BI_SIZE_LABEL,
			MX_BI_SIZE_VALUE,

			MX_BI_OK,
			MX_BI_CANCEL,
		};


		// == Types.
		/** Parameters passed to and returned by the dialog. */
		struct MX_BOOKMARK_PARMS {
			CBookmarks::MX_BOOKMARK				bBookmark;							/**< In: the bookmark to edit or the defaults of a new one.  Out: the bookmark. */
			bool								bEditing = false;					/**< An existing bookmark is being edited (the button says Update). */
			uint64_t							ui64Bias = 0;						/**< The custom starting address (added to the start address shown). */
			uint64_t							ui64DataSize = 0;					/**< The size of the data. */
		};


		// == Functions.
		/**
		 * Shows the Add/Edit Bookmark dialog.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
		 *
		 * \param _pwParent The parent window.
		 * \param _bpParms The bookmark on input and the bookmark entered on output.
		 * \return Returns TRUE if the user pressed Add/Update.
		 **/
		static DWORD							CreateBookmarkDialog( CWidget * _pwParent, MX_BOOKMARK_PARMS &_bpParms );


	protected :
		// == Members.
		/** The layout of the Add/Edit Bookmark dialog. */
		static LSW_WIDGET_LAYOUT				m_wlBookmarkDialog[];
	};

}	// namespace mx
