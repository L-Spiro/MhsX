#pragma once
#include "../MXMhsX.h"
#include "../Search/MXSearcher.h"
#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * The dialog shown while the last search results are backed up to disk.  It closes itself when the backup is done.
	 **/
	class CSearchBackupWaitWindow : public lsw::CMainWindow {
	public :
		CSearchBackupWaitWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * The WM_INITDIALOG handler.  Starts checking the backup.
		 *
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED					InitDialog();

		/**
		 * The WM_CLOSE handler.  Closes the dialog without waiting further.
		 *
		 * \return Returns LSW_H_HANDLED.
		 **/
		virtual LSW_HANDLED					Close();

		/**
		 * The WM_TIMER handler.  Updates the progress and closes the dialog when the backup is done.
		 *
		 * \param _uiptrId The timer ID.
		 * \param _tpProc The timer callback.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED					Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc );


	protected :
		// == Members.
		/** The searcher whose backup is awaited. */
		CSearcher *							m_psSearcher;
		/** The ID of the timer. */
		static constexpr UINT_PTR			MX_TIMER_ID = 0x5B57;


		// == Functions.
		/**
		 * Updates the progress and closes the dialog when the backup is done.
		 **/
		void								Check();
	};

}	// namespace mx
