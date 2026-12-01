#pragma once

#include "../MXMhsX.h"
#include "../Search/MXSearcher.h"
#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * The layout of the dialog shown while the last search results are backed up to disk.
	 **/
	class CSearchBackupWaitLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_SEARCH_BACKUP_WAIT_IDS : WORD {
			MX_SBW_NONE,
			MX_SBW_MAINWINDOW					= 7200,
			MX_SBW_LABEL,
			MX_SBW_PROGRESSBAR,
		};


		// == Functions.
		/**
		 * Shows the dialog until the backup finishes.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
		 *
		 * \param _pwParent The parent window.
		 * \param _psSearcher The searcher whose backup is awaited.
		 * \return Returns TRUE if the backup finished or FALSE if the dialog was closed first.
		 **/
		static BOOL								CreateSearchBackupWaitDialog( CWidget * _pwParent, CSearcher * _psSearcher );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT				m_wlSearchBackupWaitDialog[];
	};

}	// namespace mx
