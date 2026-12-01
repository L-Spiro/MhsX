#include "MXSearchBackupWaitLayout.h"
#include "MXLayoutMacros.h"
#include "MXLayoutManager.h"
#include <Base/LSWBase.h>
#include <Layout/LSWLayoutManager.h>

#include <CommCtrl.h>


namespace mx {

#define MX_SBW_W									220
#define MX_SBW_L									6
#define MX_SBW_H									(MX_SBW_L + MX_DEF_STATIC_HEIGHT * 2 + 4 + MX_DEF_PROGRESS_BAR_HEIGHT + MX_SBW_L)

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CSearchBackupWaitLayout::m_wlSearchBackupWaitDialog[] = {
		{
			MX_SEARCH_BACKUP_WAIT,					// ltType
			MX_SBW_MAINWINDOW,						// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			MX_SBW_W,								// dwWidth
			MX_SBW_H,								// dwHeight
			WS_CAPTION | WS_CLIPCHILDREN | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,	// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_DLGMODALFRAME,	// dwStyleEx
			MX_MAKE_WCHAR( _T_FF7AFD73_Saving_Search_Results ),	// pwcText
			_LEN_FF7AFD73,			// sTextLen
			MX_SBW_NONE,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_SBW_LABEL,							// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_SBW_L,								// iLeft
			MX_SBW_L,								// iTop
			MX_SBW_W - MX_SBW_L * 2,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 2,				// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_6E81B3BD_Please_wait_while_the_last_search_results_are_saved_to_disk___The_search_will_open_when_they_are_done_ ),	// pwcText
			_LEN_6E81B3BD,	// sTextLen
			MX_SBW_MAINWINDOW,						// dwParentId
		},
		{
			LSW_LT_PROGRESSBAR,						// ltType
			MX_SBW_PROGRESSBAR,						// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_SBW_L,								// iLeft
			MX_SBW_L + MX_DEF_STATIC_HEIGHT * 2 + 4,	// iTop
			MX_SBW_W - MX_SBW_L * 2,				// dwWidth
			MX_DEF_PROGRESS_BAR_HEIGHT,				// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | PBS_SMOOTH,	// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY | WS_EX_CLIENTEDGE,	// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_SBW_MAINWINDOW,						// dwParentId
		},
	};

#undef MX_SBW_H
#undef MX_SBW_L
#undef MX_SBW_W

	// == Functions.
	/**
	 * Shows the dialog until the backup finishes.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
	 *
	 * \param _pwParent The parent window.
	 * \param _psSearcher The searcher whose backup is awaited.
	 * \return Returns TRUE if the backup finished or FALSE if the dialog was closed first.
	 **/
	BOOL CSearchBackupWaitLayout::CreateSearchBackupWaitDialog( CWidget * _pwParent, CSearcher * _psSearcher ) {
		if ( !_psSearcher ) { return FALSE; }
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlSearchBackupWaitDialog, std::size( m_wlSearchBackupWaitDialog ),
			vLayouts,
			sStringsW,
			sStrings );

		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlSearchBackupWaitDialog ), _pwParent, reinterpret_cast<uint64_t>(_psSearcher) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return (ipProc == 1) ? TRUE : FALSE;
	}

}	// namespace mx
