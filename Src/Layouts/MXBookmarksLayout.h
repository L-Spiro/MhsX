#pragma once
#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * The layout of the Bookmarks window (a dockable window of the Hex Editor).
	 **/
	class CBookmarksLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_BOOKMARKS_IDS {
			MX_BKW_NONE,
			MX_BKW_MAINWINDOW												= 7400,
			MX_BKW_LIST,
		};


		// == Functions.
		/**
		 * Creates the Bookmarks window.
		 *
		 * \param _pwParent The parent (the dock target it is created in).
		 * \return Returns the window, or nullptr on failure.
		 **/
		static CWidget *													CreateBookmarksWindow( CWidget * _pwParent );


	protected :
		// == Members.
		/** The layout of the Bookmarks window. */
		static LSW_WIDGET_LAYOUT											m_wlBookmarks[];
	};

}	// namespace mx
