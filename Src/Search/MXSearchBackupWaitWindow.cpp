#include "MXSearchBackupWaitWindow.h"
#include "../Layouts/MXSearchBackupWaitLayout.h"

#include <algorithm>
#include <CommCtrl.h>


namespace mx {

	CSearchBackupWaitWindow::CSearchBackupWaitWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_psSearcher( reinterpret_cast<CSearcher *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * The WM_INITDIALOG handler.  Starts checking the backup.
	 *
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CSearchBackupWaitWindow::InitDialog() {
		CWidget::LSW_HANDLED hRet = CMainWindow::InitDialog();
		CWidget * pwBar = FindChild( CSearchBackupWaitLayout::MX_SBW_PROGRESSBAR );
		if ( pwBar ) { ::SendMessageW( pwBar->Wnd(), PBM_SETRANGE32, 0, 1000 ); }
		::SetTimer( Wnd(), MX_TIMER_ID, 50, NULL );
		Check();
		return hRet;
	}

	/**
	 * The WM_CLOSE handler.  Closes the dialog without waiting further.
	 *
	 * \return Returns LSW_H_HANDLED.
	 **/
	CWidget::LSW_HANDLED CSearchBackupWaitWindow::Close() {
		::KillTimer( Wnd(), MX_TIMER_ID );
		::EndDialog( Wnd(), 0 );
		return LSW_H_HANDLED;
	}

	/**
	 * The WM_TIMER handler.  Updates the progress and closes the dialog when the backup is done.
	 *
	 * \param _uiptrId The timer ID.
	 * \param _tpProc The timer callback.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CSearchBackupWaitWindow::Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc ) {
		if ( _uiptrId == MX_TIMER_ID ) {
			Check();
			return LSW_H_HANDLED;
		}
		return CMainWindow::Timer( _uiptrId, _tpProc );
	}

	/**
	 * Updates the progress and closes the dialog when the backup is done.
	 **/
	void CSearchBackupWaitWindow::Check() {
		if ( !m_psSearcher || !m_psSearcher->IsFlushing() ) {
			::KillTimer( Wnd(), MX_TIMER_ID );
			::EndDialog( Wnd(), 1 );
			return;
		}
		m_psSearcher->HurryFlush();
		CWidget * pwBar = FindChild( CSearchBackupWaitLayout::MX_SBW_PROGRESSBAR );
		if ( pwBar ) {
			::SendMessageW( pwBar->Wnd(), PBM_SETPOS, static_cast<WPARAM>(std::clamp( m_psSearcher->FlushProgress(), 0.0, 1.0 ) * 1000.0), 0 );
		}
	}

}	// namespace mx
