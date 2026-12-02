#include "MXBookmarksWindow.h"
#include "../Layouts/MXBookmarksLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Layouts/MXUiIds.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <CommCtrl.h>
#include <windowsx.h>


namespace mx {

	/** The ID of the list's subclass. */
	static constexpr UINT_PTR							MX_BOOKMARKS_LIST_SUBCLASS = 0x4D58424B;
	/** How often the bookmarks are checked for changes (milliseconds). */
	static constexpr UINT								MX_BOOKMARKS_REFRESH_MS = 250;

	// == CBookmarksListView.
	CBookmarksListView::CBookmarksListView( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CListView( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ) {
	}

	/**
	 * The WM_NOTIFY -> NM_CUSTOMDRAW -> CDDS_ITEMPREPAINT handler.  Asks for the sub-items to be drawn one by one.
	 *
	 * \param _lpcdParm The notification.
	 * \return Returns the custom-draw flags.
	 **/
	DWORD CBookmarksListView::Notify_CustomDraw_ItemPrePaint( LPNMLVCUSTOMDRAW _lpcdParm ) {
		const DWORD dwRet = CParent::Notify_CustomDraw_ItemPrePaint( _lpcdParm );
		m_crText = _lpcdParm->clrText;
		m_crTextBk = _lpcdParm->clrTextBk;
		return dwRet | CDRF_NOTIFYSUBITEMDRAW;
	}

	/**
	 * The WM_NOTIFY -> NM_CUSTOMDRAW -> CDDS_ITEMPREPAINT | CDDS_SUBITEM handler.  Draws a swatch of the color of the bookmark in
	 *	the Color column.
	 *
	 * \param _lpcdParm The notification.
	 * \return Returns the custom-draw flags.
	 **/
	DWORD CBookmarksListView::Notify_CustomDraw_ItemPrePaintSubItem( LPNMLVCUSTOMDRAW _lpcdParm ) {
		CBookmarksWindow * pbwOwner = static_cast<CBookmarksWindow *>(CWidget::Parent());
		if ( pbwOwner && _lpcdParm->iSubItem == 5 && _lpcdParm->nmcd.hdc ) {
			RECT rCell = {};
			if ( ListView_GetSubItemRect( Wnd(), int( _lpcdParm->nmcd.dwItemSpec ), 5, LVIR_BOUNDS, &rCell ) ) {
				COLORREF crBack = ListView_GetBkColor( Wnd() );
				if ( crBack == CLR_NONE ) { crBack = ::GetSysColor( COLOR_WINDOW ); }
				::FillRect( _lpcdParm->nmcd.hdc, &rCell, lsw::CBase::BrushCache().Brush( crBack ) );
				RECT rSwatch = rCell;
				::InflateRect( &rSwatch, -3, -2 );
				if ( rSwatch.right > rSwatch.left && rSwatch.bottom > rSwatch.top ) {
					::FillRect( _lpcdParm->nmcd.hdc, &rSwatch, lsw::CBase::BrushCache().Brush( pbwOwner->RowColor( int( _lpcdParm->nmcd.dwItemSpec ) ) ) );
					::FrameRect( _lpcdParm->nmcd.hdc, &rSwatch, lsw::CBase::BrushCache().Brush( ::GetSysColor( COLOR_BTNSHADOW ) ) );
				}
				return CDRF_SKIPDEFAULT;
			}
		}
		_lpcdParm->clrText = m_crText;
		_lpcdParm->clrTextBk = m_crTextBk;
		return CDRF_NEWFONT;
	}

	/**
	 * Handles LVN_ITEMCHANGED.  A newly focused bookmark is selected in the hex editor.
	 *
	 * \param _lplvParm The notification.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarksListView::Notify_ItemChanged( LPNMLISTVIEW _lplvParm ) {
		CBookmarksWindow * pbwOwner = static_cast<CBookmarksWindow *>(CWidget::Parent());
		if ( pbwOwner && _lplvParm ) { pbwOwner->ItemChanged( _lplvParm ); }
		return LSW_H_HANDLED;
	}


	// == CBookmarksWindow.
	CBookmarksWindow::CBookmarksWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CDockable( _wlLayout.AddStyle( WS_CLIPCHILDREN ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ) {
	}
	CBookmarksWindow::~CBookmarksWindow() {
		m_tRefresh.Stop();
		CListView * plvList = ListView();
		if ( plvList && plvList->Wnd() ) {
			::RemoveWindowSubclass( plvList->Wnd(), ListSubclassProc, MX_BOOKMARKS_LIST_SUBCLASS );
		}
		m_pbhHost = nullptr;
	}

	// == Functions.
	/**
	 * Handles WM_INITDIALOG.  Sets up the list and starts watching the bookmarks.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarksWindow::InitDialog() {
		CListView * plvList = ListView();
		if ( plvList ) {
			const DWORD dwExStyle = LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP;
			::SendMessageW( plvList->Wnd(), LVM_SETEXTENDEDLISTVIEWSTYLE, dwExStyle, dwExStyle );
			plvList->SetColumnWidth( plvList->AddColumn( _DEC_WS_FE11D138_Name.c_str() ), 110 );
			plvList->SetColumnWidth( plvList->AddColumn( _DEC_WS_DCB67730_Value.c_str() ), 110 );
			plvList->SetColumnWidth( plvList->AddColumn( _DEC_WS_5EB87A8B_Start.c_str() ), 80 );
			plvList->SetColumnWidth( plvList->AddColumn( _DEC_WS_57F28B54_Size.c_str() ), 70 );
			plvList->SetColumnWidth( plvList->AddColumn( _DEC_WS_2CECF817_Type.c_str() ), 90 );
			plvList->SetColumnWidth( plvList->AddColumn( _DEC_WS_A79767ED_Color.c_str() ), 56 );
			::SetWindowSubclass( plvList->Wnd(), ListSubclassProc, MX_BOOKMARKS_LIST_SUBCLASS, reinterpret_cast<DWORD_PTR>(this) );
		}
		m_tRefresh.Start( Wnd(), MX_TI_BOOKMARKS_REFRESH, MX_BOOKMARKS_REFRESH_MS, nullptr );
		Refresh( true );
		return CParent::InitDialog();
	}

	/**
	 * Handles WM_CONTEXTMENU.  Shows the Bookmarks menu.
	 *
	 * \param _pwControl The control that was right-clicked.
	 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarksWindow::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		CListView * plvList = ListView();
		if ( !plvList ) { return LSW_H_CONTINUE; }
		const int iFocused = FocusedRow();
		POINT ptMenu = { _iX, _iY };
		if ( _iX == -1 && _iY == -1 ) {
			RECT rItem = {};
			if ( iFocused >= 0 && ListView_GetItemRect( plvList->Wnd(), iFocused, &rItem, LVIR_BOUNDS ) ) {
				ptMenu = { rItem.left + 16, rItem.bottom };
			}
			else {
				ptMenu = { 0, 0 };
			}
			::ClientToScreen( plvList->Wnd(), &ptMenu );
		}
		const bool bRows = ListView_GetItemCount( plvList->Wnd() ) > 0;
		const bool bSelected = bRows && ListView_GetSelectedCount( plvList->Wnd() ) != 0;
		const bool bFocused = bRows && iFocused >= 0;
		LSW_MENU_ITEM miMain[] = {
			//bIsSeperator	dwId						bCheckable	bChecked	bEnabled	lpwcText, stTextLen							bSkip
			{ FALSE,		MX_BKC_GO_TO,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D23686FD__Go_To, _LEN_D23686FD ),								FALSE },
			{ FALSE,		MX_BKC_EDIT,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9F879295__Edit_Bookmark___, _LEN_9F879295 ),					FALSE },
			{ FALSE,		MX_BKC_DELETE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BD7D0BCA__Delete, _LEN_BD7D0BCA ),								FALSE },
			{ TRUE,			0,							FALSE,		FALSE,		FALSE,		nullptr,  0,								FALSE },
			{ FALSE,		MX_BKC_CLEAR,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_48EC6BBF_Clear__All_Bookmarks, _LEN_48EC6BBF ),				FALSE },
		};
		const LSW_MENU_LAYOUT miMenus[] = {
			{ 1, 0, 0, std::size( miMain ), miMain },
		};
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		HMENU hMenu = plmLayout ? plmLayout->CreateDisplayPopupMenu( miMenus, std::size( miMenus ) ) : NULL;
		if ( !hMenu ) { return LSW_H_HANDLED; }
		::EnableMenuItem( hMenu, MX_BKC_GO_TO, MF_BYCOMMAND | (bFocused ? MF_ENABLED : MF_GRAYED) );
		::EnableMenuItem( hMenu, MX_BKC_EDIT, MF_BYCOMMAND | (bFocused ? MF_ENABLED : MF_GRAYED) );
		::EnableMenuItem( hMenu, MX_BKC_DELETE, MF_BYCOMMAND | (bSelected ? MF_ENABLED : MF_GRAYED) );
		::EnableMenuItem( hMenu, MX_BKC_CLEAR, MF_BYCOMMAND | (bRows ? MF_ENABLED : MF_GRAYED) );
		const UINT uiCmd = static_cast<UINT>(::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, ptMenu.x, ptMenu.y, 0, Wnd(), nullptr ));
		::DestroyMenu( hMenu );
		if ( !m_pbhHost ) { return LSW_H_HANDLED; }
		switch ( uiCmd ) {
			case MX_BKC_GO_TO : {
				if ( iFocused >= 0 ) { m_pbhHost->BookmarksGoTo( size_t( iFocused ) ); }
				break;
			}
			case MX_BKC_EDIT : {
				if ( iFocused >= 0 ) { m_pbhHost->BookmarksEdit( size_t( iFocused ) ); }
				break;
			}
			case MX_BKC_DELETE : {
				const std::vector<size_t> vRows = SelectedRows();
				if ( vRows.size() ) { m_pbhHost->BookmarksDelete( vRows ); }
				break;
			}
			case MX_BKC_CLEAR : {
				m_pbhHost->BookmarksClear();
				break;
			}
		}
		Refresh( false );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_TIMER.  Updates the list when the bookmarks or their values change.
	 *
	 * \param _uiptrId The timer identifier.
	 * \param _tpProc The timer callback, if any.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarksWindow::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_TI_BOOKMARKS_REFRESH ) { return LSW_H_CONTINUE; }
		if ( !::IsWindowVisible( Wnd() ) ) { return LSW_H_HANDLED; }
		Refresh( false );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_NOTIFY -> NM_DBLCLK.  Edits the bookmark that was double-clicked.
	 *
	 * \param _phHdr The notification.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarksWindow::DblClk( const LPNMITEMACTIVATE _phHdr ) {
		CListView * plvList = ListView();
		if ( !_phHdr || !plvList || _phHdr->hdr.hwndFrom != plvList->Wnd() ) { return LSW_H_CONTINUE; }
		if ( _phHdr->iItem >= 0 && m_pbhHost ) {
			m_pbhHost->BookmarksEdit( size_t( _phHdr->iItem ) );
			Refresh( false );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Sets the object that supplies the bookmarks.
	 *
	 * \param _pbhHost The host.
	 **/
	void CBookmarksWindow::SetHost( CBookmarksHost * _pbhHost ) {
		m_pbhHost = _pbhHost;
		Refresh( true );
	}

	/**
	 * Updates the list if the bookmarks changed, and the values.
	 *
	 * \param _bForce If true, the list is rebuilt even if the bookmarks did not change.
	 **/
	void CBookmarksWindow::Refresh( bool _bForce ) {
		CListView * plvList = ListView();
		if ( !plvList ) { return; }
		const CHexEditorInterface * pheiSource = nullptr;
		uint64_t ui64Revision = 0;
		const std::vector<CBookmarks::MX_BOOKMARK> * pvList = m_pbhHost ? m_pbhHost->BookmarksList( pheiSource, ui64Revision ) : nullptr;
		const uint64_t ui64Bias = m_pbhHost ? m_pbhHost->BookmarksStartingAddress() : 0;
		const COLORREF crDefault = m_pbhHost ? MX_GetRgbValue( m_pbhHost->BookmarksDefaultColor() ) : RGB( 0x00, 0x7F, 0x7F );
		try {
			if ( _bForce || !m_bHaveRevision || ui64Revision != m_ui64Revision || pheiSource != m_pheiSource || ui64Bias != m_ui64Bias ) {
				const int iFocused = (pheiSource == m_pheiSource) ? FocusedRow() : -1;
				m_ui64Revision = ui64Revision;
				m_bHaveRevision = true;
				m_pheiSource = pheiSource;
				m_ui64Bias = ui64Bias;
				m_bUpdating = true;
				::SendMessageW( plvList->Wnd(), WM_SETREDRAW, FALSE, 0 );
				ListView_DeleteAllItems( plvList->Wnd() );
				m_vColors.clear();
				m_vValues.clear();
				const size_t sTotal = pvList ? std::min<size_t>( pvList->size(), size_t( INT_MAX ) ) : 0;
				for ( size_t I = 0; I < sTotal; ++I ) {
					const CBookmarks::MX_BOOKMARK & bThis = (*pvList)[I];
					const CSecureWString swsName = bThis.swsName.empty() ? _DEC_WS_AA654656__bookmark_ : bThis.swsName;
					const INT iItem = plvList->InsertItem( swsName.c_str(), LPARAM( I ) );
					if ( iItem < 0 ) { break; }
					m_vValues.push_back( ValueOf( I, bThis ) );
					plvList->SetItemText( iItem, MX_COL_VALUE, m_vValues.back().c_str() );
					std::wstring wsText;
					CUtilities::ToHex( bThis.ui64Start + ui64Bias, wsText, 1, true );
					plvList->SetItemText( iItem, MX_COL_START, wsText.c_str() );
					wsText.clear();
					CUtilities::ToHex( bThis.ui64Size, wsText, 1, true );
					plvList->SetItemText( iItem, MX_COL_SIZE, wsText.c_str() );
					plvList->SetItemText( iItem, MX_COL_TYPE, CBookmarks::TypeText( bThis ).c_str() );
					m_vColors.push_back( bThis.bCustomColor ? MX_GetRgbValue( bThis.crBack ) : crDefault );
				}
				if ( iFocused >= 0 && iFocused < ListView_GetItemCount( plvList->Wnd() ) ) {
					ListView_SetItemState( plvList->Wnd(), iFocused, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED );
				}
				m_bUpdating = false;
				::SendMessageW( plvList->Wnd(), WM_SETREDRAW, TRUE, 0 );
				::InvalidateRect( plvList->Wnd(), nullptr, FALSE );
				return;
			}
			if ( !pvList ) { return; }
			const size_t sTotal = std::min( pvList->size(), m_vValues.size() );
			for ( size_t I = 0; I < sTotal; ++I ) {
				std::wstring wsValue = ValueOf( I, (*pvList)[I] );
				if ( wsValue != m_vValues[I] ) {
					m_vValues[I] = std::move( wsValue );
					plvList->SetItemText( int( I ), MX_COL_VALUE, m_vValues[I].c_str() );
				}
			}
		}
		catch ( ... ) {
			m_bUpdating = false;
			::SendMessageW( plvList->Wnd(), WM_SETREDRAW, TRUE, 0 );
		}
	}

	/**
	 * Called when an item of the list changes state.  A newly focused bookmark is selected in the hex editor.
	 *
	 * \param _lplvParm The notification.
	 **/
	void CBookmarksWindow::ItemChanged( LPNMLISTVIEW _lplvParm ) {
		if ( m_bUpdating || !m_pbhHost || _lplvParm->iItem < 0 || !(_lplvParm->uChanged & LVIF_STATE) ) { return; }
		if ( (_lplvParm->uNewState & LVIS_FOCUSED) && !(_lplvParm->uOldState & LVIS_FOCUSED) ) {
			m_pbhHost->BookmarksGoTo( size_t( _lplvParm->iItem ) );
		}
	}

	/**
	 * Gets the color of the Color column of a row.
	 *
	 * \param _iRow The row.
	 * \return Returns the color (RGB()).
	 **/
	COLORREF CBookmarksWindow::RowColor( int _iRow ) const {
		return (_iRow >= 0 && size_t( _iRow ) < m_vColors.size()) ? m_vColors[size_t( _iRow )] : RGB( 0x00, 0x7F, 0x7F );
	}

	/**
	 * Determines whether the keyboard focus is in the window.
	 *
	 * \return Returns true if the window or one of its children has the focus.
	 **/
	bool CBookmarksWindow::HasFocus() const {
		HWND hFocus = ::GetFocus();
		return hFocus && Wnd() && (hFocus == Wnd() || ::IsChild( Wnd(), hFocus ));
	}

	/**
	 * Gets the list view.
	 *
	 * \return Returns the list view, or nullptr.
	 **/
	CListView * CBookmarksWindow::ListView() {
		CWidget * pwList = FindChild( CBookmarksLayout::MX_BKW_LIST );
		return pwList ? static_cast<CListView *>(pwList) : nullptr;
	}

	/**
	 * Gets the focused row.
	 *
	 * \return Returns the focused row, or -1.
	 **/
	int CBookmarksWindow::FocusedRow() {
		CListView * plvList = ListView();
		if ( !plvList ) { return -1; }
		return ListView_GetNextItem( plvList->Wnd(), -1, LVNI_FOCUSED );
	}

	/**
	 * Gets the selected rows.
	 *
	 * \return Returns the indices of the selected rows.
	 **/
	std::vector<size_t> CBookmarksWindow::SelectedRows() {
		std::vector<size_t> vRet;
		CListView * plvList = ListView();
		if ( !plvList ) { return vRet; }
		try {
			for ( int iRow = ListView_GetNextItem( plvList->Wnd(), -1, LVNI_SELECTED ); iRow >= 0; iRow = ListView_GetNextItem( plvList->Wnd(), iRow, LVNI_SELECTED ) ) {
				vRet.push_back( size_t( iRow ) );
			}
		}
		catch ( ... ) { vRet.clear(); }
		return vRet;
	}

	/**
	 * Gets the text of the Value column of a bookmark.
	 *
	 * \param _sIdx The index of the bookmark.
	 * \param _bBookmark The bookmark.
	 * \return Returns the text.
	 **/
	std::wstring CBookmarksWindow::ValueOf( size_t _sIdx, const CBookmarks::MX_BOOKMARK &_bBookmark ) {
		std::vector<uint8_t> vData;
		if ( !m_pbhHost || !m_pbhHost->BookmarksRead( _sIdx, vData ) ) { return std::wstring(); }
		return std::wstring( CBookmarks::ValueText( _bBookmark, vData ).c_str() );
	}

	/**
	 * The window procedure of the list (a click on the focused row selects its bookmark again; Enter selects the bookmark in the
	 *	hex editor; Delete removes the selected bookmarks).
	 *
	 * \param _hWnd The list.
	 * \param _uMsg The message.
	 * \param _wParam The message's WPARAM.
	 * \param _lParam The message's LPARAM.
	 * \param _uIdSubclass The ID of the subclass.
	 * \param _dwRefData The window (CBookmarksWindow *).
	 * \return Returns the result of the message.
	 **/
	LRESULT CALLBACK CBookmarksWindow::ListSubclassProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR /*_uIdSubclass*/, DWORD_PTR _dwRefData ) {
		CBookmarksWindow * pbwThis = reinterpret_cast<CBookmarksWindow *>(_dwRefData);
		switch ( _uMsg ) {
			case WM_LBUTTONDOWN : {
				if ( !pbwThis ) { break; }
				const int iBefore = pbwThis->FocusedRow();
				LVHITTESTINFO htiHit = {};
				htiHit.pt = { GET_X_LPARAM( _lParam ), GET_Y_LPARAM( _lParam ) };
				const int iHit = ListView_HitTest( _hWnd, &htiHit );
				const LRESULT lrRet = ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam );
				if ( iHit >= 0 && iHit == iBefore && pbwThis->m_pbhHost && !(_wParam & (MK_SHIFT | MK_CONTROL)) ) {
					pbwThis->m_pbhHost->BookmarksGoTo( size_t( iHit ) );
				}
				return lrRet;
			}
			case WM_KEYDOWN : {
				if ( !pbwThis || !pbwThis->m_pbhHost ) { break; }
				if ( _wParam == VK_RETURN ) {
					const int iRow = pbwThis->FocusedRow();
					if ( iRow >= 0 ) { pbwThis->m_pbhHost->BookmarksGoTo( size_t( iRow ) ); }
					return 0;
				}
				if ( _wParam == VK_DELETE ) {
					const std::vector<size_t> vRows = pbwThis->SelectedRows();
					if ( vRows.size() ) {
						pbwThis->m_pbhHost->BookmarksDelete( vRows );
						pbwThis->Refresh( false );
					}
					return 0;
				}
				break;
			}
			case WM_GETDLGCODE : {
				if ( _lParam && reinterpret_cast<const MSG *>(_lParam)->message == WM_KEYDOWN && reinterpret_cast<const MSG *>(_lParam)->wParam == VK_RETURN ) {
					return ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam ) | DLGC_WANTMESSAGE;
				}
				break;
			}
			case WM_NCDESTROY : {
				::RemoveWindowSubclass( _hWnd, ListSubclassProc, MX_BOOKMARKS_LIST_SUBCLASS );
				break;
			}
		}
		return ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam );
	}

}	// namespace mx
