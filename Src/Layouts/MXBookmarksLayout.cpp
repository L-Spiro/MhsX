#include "MXBookmarksLayout.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"
#include "MXLayoutMacros.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>
#include <Layout/LSWLayoutManager.h>


namespace mx {

	// == Members.
	// The layout of the Bookmarks window.
	LSW_WIDGET_LAYOUT CBookmarksLayout::m_wlBookmarks[] = {
		{
			MX_BOOKMARKS_WINDOW,					// ltType
			MX_BKW_MAINWINDOW,						// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			0,										// iLeft
			0,										// iTop
			520,									// dwWidth
			200,									// dwHeight
			WS_VISIBLE,								// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_FA2343E3_Bookmarks ),		// pwcText
			_LEN_FA2343E3,						// sTextLen
			0,										// dwParentId
			MX_PARENT_VCLEFT,						// pcLeftSizeExp
			MX_PARENT_VCRIGHT,						// pcRightSizeExp
			MX_PARENT_VCTOP,						// pcTopSizeExp
			MX_PARENT_VCBOTTOM,						// pcBottomSizeExp
			nullptr, 0,								// pcWidthSizeExp
			nullptr, 0,								// pcHeightSizeExp
		},
		{
			MX_BOOKMARKS_LIST,						// ltType
			MX_BKW_LIST,							// wId
			WC_LISTVIEWW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			0,										// dwWidth
			0,										// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS,	// dwStyle
			WS_EX_CLIENTEDGE,						// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BKW_MAINWINDOW,						// dwParentId
			MX_PARENT_VCLEFT,						// pcLeftSizeExp
			MX_PARENT_VCRIGHT,						// pcRightSizeExp
			MX_PARENT_VCTOP,						// pcTopSizeExp
			MX_PARENT_VCBOTTOM,						// pcBottomSizeExp
			nullptr, 0,								// pcWidthSizeExp
			nullptr, 0,								// pcHeightSizeExp
		},
	};

	// == Functions.
	/**
	 * Creates the Bookmarks window.
	 *
	 * \param _pwParent The parent (the dock target it is created in).
	 * \return Returns the window, or nullptr on failure.
	 **/
	CWidget * CBookmarksLayout::CreateBookmarksWindow( CWidget * _pwParent ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlBookmarks, std::size( m_wlBookmarks ),
			vLayouts,
			sStringsW,
			sStrings );

		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		CWidget * pwThis = plmLayout->CreateWindowX( &vLayouts[0], std::size( m_wlBookmarks ), nullptr, 0, _pwParent );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return pwThis;
	}

}	// namespace mx
