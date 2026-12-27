#include "LSWMultiSplitter.h"
#include "../Base/LSWBase.h"
#include "../Brush/LSWBrush.h"
#include "../Docking/LSWDockable.h"
#include "../Images/LSWBitmap.h"
#include "../Layout/LSWLayoutManager.h"
#include "../Tab/LSWTab.h"

#include <algorithm>

namespace lsw {

	// == Members.
	// IDs.
	DWORD CMultiSplitter::m_dwIds = 0;
	// The control ID given to the next group's tab control.
	WORD CMultiSplitter::m_wNextGroupId = 0xF000;

	CMultiSplitter::CMultiSplitter( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		CWidget( _wlLayout.ChangeClass( reinterpret_cast<LPCWSTR>(CBase::MultiSplitterAtom()) ).AddStyle( WS_CLIPCHILDREN ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_iBarWidth( 4 ),
		m_pmlDragLayer( nullptr ),
		m_sDragBarIndex( 0 ),
		m_bSetCursorToggle( false )/*,
		m_iHorPos( 10 ),
		m_iVertPos( 10 )*/ {
		m_meRoot.u.pmlLayer = nullptr;
		m_meRoot.dwId = ++m_dwIds;
		m_meRoot.iDist = 500;
		m_meRoot.bContainsWidget = FALSE;
		m_meRoot.bLockToFar = FALSE;
		m_meDragRootCopy = m_meRoot;
	}
	CMultiSplitter::~CMultiSplitter() {
		m_bDestroying = true;
		m_vGroups.clear();
		for ( size_t I = m_vLayers.size(); I--; ) {
			LSW_MS_LAYER * pmlTemp = m_vLayers[I];
			m_vLayers[I] = nullptr;
			delete pmlTemp;
		}
		m_vLayers.clear();


		for ( size_t I = m_vDragLayersCopy.size(); I--; ) {
			LSW_MS_LAYER * pmlTemp = m_vDragLayersCopy[I];
			m_vDragLayersCopy[I] = nullptr;
			delete pmlTemp;
		}
		m_vDragLayersCopy.clear();

		
	}

	// == Functions.
	// Attach a widget.
	bool CMultiSplitter::Attach( const LSW_DT_ATTACH &_maAttach ) {
		if ( !_maAttach.pwWidget ) { return false; }
		LSW_SETREDRAW srRedraw( this );
		if ( IsAttached( _maAttach.pwWidget ) ) {
			for ( size_t I = 0; I < 64 && Detach( WORD( _maAttach.pwWidget->Id() ), m_meRoot ); ++I ) {}
			if ( IsAttached( _maAttach.pwWidget ) ) { PurgeWidget( _maAttach.pwWidget ); }
		}
		return Attach( _maAttach, m_meRoot );
	}

	// Detaches a widget given its ID.
	bool CMultiSplitter::Detach( WORD _wId ) {
		LSW_SETREDRAW srRedraw( this );
		bool bRet = false;
		for ( size_t I = 0; I < 64 && Detach( _wId, m_meRoot ); ++I ) { bRet = true; }
		return bRet;
	}

	/**
	 * Determines whether a widget is docked here, either in a rectangle of its own or in a group of tabbed dockables.
	 *
	 * \param _pwWidget The widget.
	 * \return Returns true if the widget is docked here.
	 **/
	bool CMultiSplitter::IsAttached( const CWidget * _pwWidget ) const {
		if ( !_pwWidget ) { return false; }
		for ( const auto & mgGroup : m_vGroups ) {
			if ( std::find( mgGroup.vMembers.begin(), mgGroup.vMembers.end(), _pwWidget ) != mgGroup.vMembers.end() ) { return true; }
		}
		return FindCellByWidget( _pwWidget, const_cast<LSW_MS_RECT &>(m_meRoot) ) != nullptr;
	}

	// Client rectangle.
	LSW_RECT CMultiSplitter::ClientRect( const CWidget * pwChild ) const {
		if ( pwChild ) {
			size_t sMember;
			const size_t sGroup = FindGroupOfMember( WORD( pwChild->Id() ), sMember );
			if ( sGroup != SIZE_MAX && m_vGroups[sGroup].vMembers[sMember] == pwChild ) {
				LSW_MS_RECT * pmrCell = FindCellByWidget( m_vGroups[sGroup].ptTab, const_cast<LSW_MS_RECT &>(m_meRoot) );
				if ( pmrCell ) {
					LSW_RECT rRect = pmrCell->rRect;
					m_vGroups[sGroup].ptTab->AdjustRect( FALSE, &rRect );
					return rRect;
				}
			}
		}
		if ( pwChild ) {
			const LSW_MS_RECT * pmrCell = FindCellByWidget( pwChild, const_cast<LSW_MS_RECT &>(m_meRoot) );
			if ( pmrCell ) { return pmrCell->rRect; }
		}
		return m_meRoot.rRect;
	}

	// Given a point, an LSW_DT_ATTACH structure is filled that another control could use to
	//	add a control into this splitter.  Also returned is a rectangle that can be used to
	//	draw an attach point during a drag operation.
	// In other words, a user drags a dockable control over this multi-splitter and this tells
	//	it where it can add the control and gives it a rectangle to draw.
	// The distance from the given point to the attachment point is returned.  This is always
	//	the distance to the closest attachment point, and the caller can use this to decide if
	//	attaching a control is possible.  Whatever control is being dragged should be dragged
	//	close enough to an attachment point for attachment to be possible.
	// Returned distance is squared.
	LONG CMultiSplitter::GetAttachPoint( const POINT &_pPoint, LSW_DT_ATTACH &_maAttach, INT _iSizeSuggestion,
		LSW_RECT &_rDrawRect ) {
		_maAttach.pwWidget = nullptr;

		POINT pClientPoint = _pPoint;
		::ScreenToClient( Wnd(), &pClientPoint );

		// During a drag, the layout as it will be once the dragged widget has been detached.
		const LSW_MS_RECT & mrRoot = AttachRoot();

		// If there is nothing attached.
		if ( !mrRoot.u.pmlLayer && !mrRoot.bContainsWidget ) {
			// User can drag anywhere.  The whole rectangle is returned.
			_maAttach.atAttachTo = LSW_AT_LEFT;			// Ignored when you attach the first widget.
			_maAttach.dwId = mrRoot.dwId;
			_rDrawRect = mrRoot.rRect;
			_rDrawRect = _rDrawRect.MapToDeskTop( Wnd() );
			return 0;
		}

		// If only one widget is attached.
		if ( mrRoot.u.pqWidget && mrRoot.bContainsWidget ) {
			LONG lWinDist = LONG_MAX;
			// Check each side of the widget.
			static const LSW_ATTACH_TYPE atAttaches[] = {
				LSW_AT_LEFT,
				LSW_AT_RIGHT,
				LSW_AT_TOP,
				LSW_AT_BOTTOM,
			};
			LSW_RECT rRect = mrRoot.rRect;
			for ( size_t I = 0; I < LSW_ELEMENTS( atAttaches ); ++I ) {
				LSW_DT_ATTACH maAttach;
				INT iDist = 500;
				if ( atAttaches[I] == LSW_AT_LEFT || atAttaches[I] == LSW_AT_RIGHT ) {
					iDist = std::min( iDist, static_cast<INT>(rRect.Width()) );
				}
				else {
					iDist = std::min( iDist, static_cast<INT>(rRect.Height()) );
				}
				LSW_RECT rAttachrectTemp;
				LONG lDist = GetAttachPoint( pClientPoint, maAttach, rAttachrectTemp,
					rRect, rRect, iDist, mrRoot.dwId, atAttaches[I], _iSizeSuggestion );
				if ( lDist < lWinDist ) {
					lWinDist = lDist;
					_maAttach = maAttach;
					_rDrawRect = rAttachrectTemp;
				}
			}
			{
				LSW_DT_ATTACH maAttach;
				LSW_RECT rAttachrectTemp;
				LONG lDist = GetTabAttachPoint( pClientPoint, maAttach, rAttachrectTemp, mrRoot );
				if ( lDist < lWinDist ) {
					lWinDist = lDist;
					_maAttach = maAttach;
					_rDrawRect = rAttachrectTemp;
				}
			}
			_rDrawRect = _rDrawRect.MapToDeskTop( Wnd() );
			return lWinDist;
		}

		// If more than 1 widget is attached.
		if ( mrRoot.u.pmlLayer && !mrRoot.bContainsWidget ) {
			LONG lRet = GetAttachPoint( pClientPoint, _maAttach, _rDrawRect,
				(*mrRoot.u.pmlLayer), _iSizeSuggestion );
			_rDrawRect = _rDrawRect.MapToDeskTop( Wnd() );
			return lRet;
		}

		// Can never get hit.
		return LONG_MAX;
	}

	/**
	 * Called when a dockable starts being dragged.  A copy of the layout is made with the dragged widget detached from it (if it
	 *	is attached here), exactly as Detach() would leave it, and GetAttachPoint() works on that copy until EndDragPreview() is
	 *	called.  The previews then show where the widget will go once it has been taken out of its current place.
	 *
	 * \param _pwDragging The widget being dragged.
	 **/
	void CMultiSplitter::BeginDragPreview( const CWidget * _pwDragging ) {
		EndDragPreview();
		// If the copy cannot be made, the actual layout is used (as before).
		m_bDragPreview = CopyLayerTreeForDrag( _pwDragging );
		if ( !m_bDragPreview ) { EndDragPreview(); }
	}

	/**
	 * Frees the copy of the layout made by BeginDragPreview().  GetAttachPoint() goes back to using the actual layout.
	 **/
	void CMultiSplitter::EndDragPreview() {
		m_bDragPreview = false;
		for ( size_t I = m_vDragLayersCopy.size(); I--; ) {
			LSW_MS_LAYER * pmlTemp = m_vDragLayersCopy[I];
			m_vDragLayersCopy[I] = nullptr;
			delete pmlTemp;
		}
		m_vDragLayersCopy.clear();
		m_meDragRootCopy.u.pmlLayer = nullptr;
		m_meDragRootCopy.bContainsWidget = FALSE;
	}

	/**
	 * Handles WM_PAINT.
	 * \brief Performs painting for the client area.
	 *
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMultiSplitter::Paint() {
		lsw::LSW_BEGINPAINT bpPaint( Wnd() );

		// Clip out child windows so we donft paint under them.
		HWND hChild = ::GetWindow( Wnd(), GW_CHILD );
		while ( hChild ) {
			if ( !IsGroupBox( hChild ) ) {
				RECT rcChild{};
				::GetWindowRect( hChild, &rcChild );
				::MapWindowPoints( nullptr, Wnd(), reinterpret_cast<POINT *>(&rcChild), 2 );

				::ExcludeClipRect(
					bpPaint.hDc,
					rcChild.left,
					rcChild.top,
					rcChild.right,
					rcChild.bottom
				);
			}

			hChild = ::GetWindow( hChild, GW_HWNDNEXT );
		}

		RECT rcClient{};
		::GetClientRect( Wnd(), &rcClient );

		// Use your splitter background brush here.
		HBRUSH hbr = ::GetSysColorBrush( COLOR_3DFACE/*COLOR_3DSHADOW*/ );
		::FillRect( bpPaint.hDc, &rcClient, hbr );

		return CWidget::LSW_H_CONTINUE;
	}

	// Draw the XOR bar.
	void CMultiSplitter::DrawXorBar( HDC _hDc, INT _iX1, INT _iY1, INT _iWidth, INT _iHeight ) {
		static WORD wDotPattern[8] = {
			0x00AA, 0x0055, 0x00AA, 0x0055,
			0x00AA, 0x0055, 0x00AA, 0x0055
		};

		CBitmap bBitmap;
		bBitmap.CreateBitmap( 8, 8, 1, 1, wDotPattern );
		CBrush bBrush;
		bBrush.CreatePatternBrush( bBitmap );
		::SetBrushOrgEx( _hDc, _iX1, _iY1, NULL );

		LSW_SELECTOBJECT soBrushOrig( _hDc, bBrush.Handle() );	// Destructor sets the original brush back.

		::PatBlt( _hDc, _iX1, _iY1, _iWidth, _iHeight, PATINVERT );
	}

	// Draw the bar for this control.
	void CMultiSplitter::DrawBar( const POINT &_pPoint ) {
		if ( !m_pmlDragLayer ) { return; }

		HDC hDc = ::GetWindowDC( Wnd() );

		LSW_RECT rCheckRect = GetBarRect( (*m_pmlDragLayer), m_sDragBarIndex );
		INT iX, iY, iWidth, iHeight;
		if ( m_pmlDragLayer->stSplitType == LSW_ST_HOR ) {
			iX = static_cast<INT>((*m_pmlDragLayer).vRects[m_sDragBarIndex].rRect.left);
			iY = GetBarYDelta( _pPoint );//GetNewBarY( _pPoint );
			iY += (*m_pmlDragLayer).vRects[m_sDragBarIndex].rRect.bottom;
			iWidth = (*m_pmlDragLayer).vRects[m_sDragBarIndex].rRect.Width();
			iHeight = m_iBarWidth;
		}
		else {
			iY = static_cast<INT>((*m_pmlDragLayer).vRects[m_sDragBarIndex].rRect.top);
			iX = GetBarXDelta( _pPoint );//GetNewBarX( _pPoint );
			iX += (*m_pmlDragLayer).vRects[m_sDragBarIndex].rRect.right;
			iWidth = m_iBarWidth;
			iHeight = (*m_pmlDragLayer).vRects[m_sDragBarIndex].rRect.Height();
		}

		DrawXorBar( hDc, iX, iY, iWidth, iHeight );

		::ReleaseDC( Wnd(), hDc );

		m_pLastPoint = _pPoint;
	}

	// Calculates the new X coordinate of a bar from dragging.  Uses m_pmlDragLayer, m_sDragBarIndex, and m_pDragStart.
	INT CMultiSplitter::GetNewBarX( const POINT &_pCurPoint ) {
		LONG lChange = GetBarXDelta( _pCurPoint );
		INT iX = static_cast<INT>(std::max( 0L, (*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist + lChange ));
		return iX;
	}

	// Calculates the new Y coordinate of a bar from dragging.  Uses m_pmlDragLayer, m_sDragBarIndex, and m_pDragStart.
	INT CMultiSplitter::GetNewBarY( const POINT &_pCurPoint ) {
		LONG lChange = GetBarYDelta( _pCurPoint );
		INT iY = static_cast<INT>(std::max( 0L, (*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist + lChange ));
		return iY;
	}

	// Calculates the X delta of a bar from dragging.  Uses m_pDragStart.
	INT CMultiSplitter::GetBarXDelta( const POINT &_pCurPoint ) { return _pCurPoint.x - m_pDragStart.x; }

	// Calculates the Y delta of a bar from dragging.  Uses m_pDragStart.
	INT CMultiSplitter::GetBarYDelta( const POINT &_pCurPoint ) { return _pCurPoint.y - m_pDragStart.y; }

	// Finds a rectangle by its ID.
	bool CMultiSplitter::FindRectById( DWORD _dwId, LSW_MS_LAYER_SEARCH &_mlsRet, LSW_MS_RECT &_mrRoot ) {
		if ( _mrRoot.dwId == _dwId ) {
			_mlsRet.pmlLayer = nullptr;
			_mlsRet.sIndex = 0;
			_mlsRet.pmrRect = &_mrRoot;
			return true;
		}
		return FindRectById( _dwId, _mrRoot.u.pmlLayer, _mlsRet );
	}

	// Finds a rectangle by its ID.
	bool CMultiSplitter::FindRectById( DWORD _dwId, LSW_MS_LAYER * _pmlLayer, LSW_MS_LAYER_SEARCH &_mlsRet ) {
		if ( !_pmlLayer ) { return false; }
		
		for ( size_t I = 0; I < _pmlLayer->vRects.size(); ++I ) {
			if ( _pmlLayer->vRects[I].dwId == _dwId ) {
				_mlsRet.pmlLayer = _pmlLayer;
				_mlsRet.sIndex = I;
				_mlsRet.pmrRect = &_pmlLayer->vRects[I];
				return true;
			}
			if ( !_pmlLayer->vRects[I].bContainsWidget ) {
				bool bRet = FindRectById( _dwId, _pmlLayer->vRects[I].u.pmlLayer, _mlsRet );
				if ( bRet ) { return true; }
			}
		}
		return false;
	}

	// Remove a child.
	void CMultiSplitter::RemoveChild( const CWidget * _pwChild ) {
		const size_t sGroup = FindGroup( _pwChild );
		if ( sGroup != SIZE_MAX ) { m_vGroups.erase( m_vGroups.begin() + sGroup ); }
		/*for ( size_t I = m_vLayers.size(); I--; ) {
			for ( size_t J = m_vLayers[I]->vRects.size(); J--; ) {
				if ( m_vLayers[I]->vRects[J].bContainsWidget && m_vLayers[I]->vRects[J].u.pqWidget == _pwChild ) {
					Detach( _pwChild->Id() );
				}
			}
			//if ( m_vLayers[I]->vRects.size() 
		}*/
		Detach( _pwChild->Id() );
		PurgeWidget( _pwChild );
		CWidget::RemoveChild( _pwChild );
	}

	/**
	 * Removes every reference to a widget from the layout (its rectangles and its places in groups), whatever its ID.  Used when
	 *	the widget is going away so that nothing can point to it afterwards.
	 *
	 * \param _pwWidget The widget.
	 **/
	void CMultiSplitter::PurgeWidget( const CWidget * _pwWidget ) {
		if ( !_pwWidget ) { return; }
		for ( auto & mgGroup : m_vGroups ) {
			for ( size_t I = mgGroup.vMembers.size(); I--; ) {
				if ( mgGroup.vMembers[I] == _pwWidget ) { mgGroup.vMembers.erase( mgGroup.vMembers.begin() + I ); }
			}
		}
		bool bChanged = false;
		if ( m_meRoot.bContainsWidget ) {
			if ( m_meRoot.u.pqWidget == _pwWidget ) {
				m_meRoot.bContainsWidget = FALSE;
				m_meRoot.u.pqWidget = nullptr;
				bChanged = true;
			}
		}
		else if ( m_meRoot.u.pmlLayer ) {
			bChanged = PurgeWidget( _pwWidget, (*m_meRoot.u.pmlLayer) );
		}
		if ( !bChanged ) { return; }
		NormalizeTree( m_meRoot, m_vLayers );
		PruneLayers( m_meRoot, m_vLayers );
		if ( !m_bDestroying && !(Parent() && Parent()->InDestructor()) ) {
			CalcRects();
			ForceSizeUpdate();
		}
	}

	/**
	 * Removes every rectangle that holds a widget from a layer and the layers under it.
	 *
	 * \param _pwWidget The widget.
	 * \param _mlLayer The layer.
	 * \return Returns true if any rectangle was removed.
	 **/
	bool CMultiSplitter::PurgeWidget( const CWidget * _pwWidget, LSW_MS_LAYER &_mlLayer ) {
		bool bRet = false;
		for ( size_t I = _mlLayer.vRects.size(); I--; ) {
			LSW_MS_RECT & mrRect = _mlLayer.vRects[I];
			if ( mrRect.bContainsWidget ) {
				if ( mrRect.u.pqWidget == _pwWidget ) {
					_mlLayer.vRects.erase( _mlLayer.vRects.begin() + I );
					bRet = true;
				}
			}
			else if ( mrRect.u.pmlLayer ) {
				bRet = PurgeWidget( _pwWidget, (*mrRect.u.pmlLayer) ) || bRet;
			}
		}
		return bRet;
	}

	// Adds a layer under a given rectangle.
	CMultiSplitter::LSW_MS_LAYER * CMultiSplitter::AddLayer( LSW_MS_RECT &_mrRect, CWidget * _pwWidget ) {
		// If the rectangle doesn't actually point to anything (an empty root node), then
		//	just make it point to the given widget.
		if ( !_mrRect.u.pqWidget ) {
			_mrRect.u.pqWidget = _pwWidget;
			_mrRect.bContainsWidget = TRUE;
			_mrRect.bLockToFar = FALSE;
			return nullptr;
		}
		// Otherwise, create a new layer and point the rectangle to it.
		LSW_MS_LAYER * pmlLayer = new( std::nothrow ) LSW_MS_LAYER();
		if ( pmlLayer ) {
			m_vLayers.push_back( pmlLayer );
			pmlLayer->vRects.push_back( _mrRect );
			_mrRect.bContainsWidget = FALSE;
			_mrRect.u.pmlLayer = pmlLayer;
			_mrRect.dwId = ++m_dwIds;
		}
		return pmlLayer;
	}

	// Fills an LSW_MS_DETACH structure with information necessary to remove a widget with the given ID.
	void CMultiSplitter::GetDetachmentInfo( WORD _wId, LSW_MS_DETACH &_mdDetach, LSW_MS_LAYER &_mlSearchLayer ) {
		_mdDetach.pmlLayer = _mdDetach.pmlParentLayer = nullptr;
		_mdDetach.sIndex = _mdDetach.sParentIndex = 0;
		for ( size_t I = 0; I < _mlSearchLayer.vRects.size(); ++I ) {
			if ( _mlSearchLayer.vRects[I].bContainsWidget && _mlSearchLayer.vRects[I].u.pqWidget ) {
				if ( _mlSearchLayer.vRects[I].u.pqWidget->Id() == _wId ) {
					_mdDetach.sIndex = I;
					_mdDetach.pmlLayer = &_mlSearchLayer;
					return;
				}
			}
			else if ( !_mlSearchLayer.vRects[I].bContainsWidget && _mlSearchLayer.vRects[I].u.pmlLayer ) {
				GetDetachmentInfo( _wId, _mdDetach, (*_mlSearchLayer.vRects[I].u.pmlLayer) );
				if ( _mdDetach.pmlLayer ) {
					if ( !_mdDetach.pmlParentLayer ) {
						_mdDetach.pmlParentLayer = &_mlSearchLayer;
						_mdDetach.sParentIndex = I;
					}
					return;
				}
			}
		}
	}

	// Calculates all of the rectangles.
	void CMultiSplitter::CalcRects() {
		::GetClientRect( Wnd(), &m_meRoot.rRect );
		if ( m_meRoot.u.pmlLayer && !m_meRoot.bContainsWidget ) {
			CalcRects( (*m_meRoot.u.pmlLayer), m_meRoot.rRect );
		}
		//::RedrawWindow( Wnd(), NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_INTERNALPAINT | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_FRAME );
		/*::InvalidateRect( Wnd(), NULL, FALSE );
		::UpdateWindow( Wnd() );*/
	}

	// Calculate rectangles.
	void CMultiSplitter::CalcRects( LSW_MS_LAYER &_mlLayer, const LSW_RECT &_rRect ) {
		for ( size_t I = 0; I < _mlLayer.vRects.size(); ++I ) {
			if ( ContainsFixedWidget( _mlLayer.vRects[I] ) ) {
				CalcRectsAroundFixed( _mlLayer, _rRect, I );
				return;
			}
		}
		LSW_RECT rCopy = _rRect;
		_mlLayer.rRect = rCopy;
		const size_t sTotal = _mlLayer.vRects.size();
		// Sort the rectangles.
		std::vector<size_t> vRects;
		vRects.reserve( _mlLayer.vRects.size() );
		// Push left/top-aligned rectangles, insert(0) the rest.
		for ( size_t I = 0; I < _mlLayer.vRects.size(); ++I ) {
			if ( _mlLayer.vRects[I].bLockToFar ) {
				vRects.insert( vRects.begin() + 0, I );
			}
			else {
				vRects.push_back( I );
			}
			//vRects.push_back( I );
		}

		int64_t i64Avail = 0, i64Req = 0;
		if ( sTotal ) {
			const LONG lExtent = (_mlLayer.stSplitType == LSW_ST_VER) ? _rRect.Width() : _rRect.Height();
			i64Avail = std::max<int64_t>( int64_t( lExtent ) - int64_t( m_iBarWidth ) * int64_t( sTotal - 1 ), 0 );
			for ( size_t I = 0; I + 1 < sTotal; ++I ) { i64Req += std::max( _mlLayer.vRects[vRects[I]].iDist, 0 ); }
		}
		const int64_t i64Allow = sTotal ? (i64Avail - std::min<int64_t>( i64Avail / int64_t( sTotal ), int64_t( m_iBarWidth ) * 8 )) : 0;
		for ( size_t I = 0; I < _mlLayer.vRects.size(); ++I ) {
			size_t sIdx = vRects[I];
			INT iDist = std::max( _mlLayer.vRects[sIdx].iDist, 0 );
			if ( i64Req > i64Allow && i64Req > 0 ) { iDist = INT( int64_t( iDist ) * i64Allow / i64Req ); }
			_mlLayer.vRects[sIdx].rRect = CalcRect( _mlLayer.vRects[sIdx], rCopy, _mlLayer.stSplitType, _mlLayer.vRects.size(), I, iDist );
			if ( !_mlLayer.vRects[sIdx].bContainsWidget && _mlLayer.vRects[sIdx].u.pmlLayer ) {
				CalcRects( (*_mlLayer.vRects[sIdx].u.pmlLayer), _mlLayer.vRects[sIdx].rRect );
			}

			if ( _mlLayer.vRects[sIdx].bLockToFar ) {
				if ( _mlLayer.stSplitType == LSW_ST_VER ) {
					rCopy.right = _mlLayer.vRects[sIdx].rRect.left - m_iBarWidth;
				}
				else {
					rCopy.bottom = _mlLayer.vRects[sIdx].rRect.top - m_iBarWidth;
				}
			}
			else {
				if ( _mlLayer.stSplitType == LSW_ST_VER ) {
					rCopy.left = _mlLayer.vRects[sIdx].rRect.right + m_iBarWidth;
				}
				else {
					rCopy.top = _mlLayer.vRects[sIdx].rRect.bottom + m_iBarWidth;
				}
			}
		}
	}

	/**
	 * Calculates the rectangles of a layer that holds the fixed (non-dockable) widget.  The rectangle holding it takes whatever space is
	 *	left, so that the rectangles before it stay the same distance from the near edge and the rectangles after it stay the same
	 *	distance from the far edge when the splitter is resized.
	 *
	 * \param _mlLayer The layer.
	 * \param _rRect The bounds of the layer.
	 * \param _sFixed The index of the rectangle that holds the fixed widget.
	 **/
	void CMultiSplitter::CalcRectsAroundFixed( LSW_MS_LAYER &_mlLayer, const LSW_RECT &_rRect, size_t _sFixed ) {
		_mlLayer.rRect = _rRect;
		const bool bVer = _mlLayer.stSplitType == LSW_ST_VER;
		const LONG lNear = bVer ? _rRect.left : _rRect.top;
		LONG lLo = lNear;
		LONG lHi = bVer ? _rRect.right : _rRect.bottom;
		const size_t sTotal = _mlLayer.vRects.size();
		LSW_RECT rClient;
		::GetClientRect( Wnd(), &rClient );
		const LONG lFixedMin = (bVer ? rClient.Width() : rClient.Height()) / 4;
		const int64_t i64Avail = std::max<int64_t>( int64_t( lHi - lLo ) - int64_t( m_iBarWidth ) * int64_t( sTotal ? sTotal - 1 : 0 ), 0 );
		const int64_t i64Allow = std::max<int64_t>( i64Avail - std::min<int64_t>( i64Avail, FixedMinExtent( _mlLayer.vRects[_sFixed], bVer, lFixedMin ) ), 0 );
		int64_t i64Req = 0;
		for ( size_t I = 0; I < sTotal; ++I ) {
			if ( I != _sFixed ) { i64Req += std::max( _mlLayer.vRects[I].iDist, 0 ); }
		}
		auto fDist = [&]( size_t _sIdx ) {
			int64_t i64Dist = std::max( _mlLayer.vRects[_sIdx].iDist, 0 );
			if ( i64Req > i64Allow && i64Req > 0 ) { i64Dist = i64Dist * i64Allow / i64Req; }
			return LONG( i64Dist );
		};
		auto fPlace = [&]( size_t _sIdx, LONG _lStart, LONG _lEnd ) {
			LSW_MS_RECT & mrThis = _mlLayer.vRects[_sIdx];
			mrThis.rRect = _rRect;
			if ( bVer ) {
				mrThis.rRect.left = _lStart;
				mrThis.rRect.right = _lEnd;
			}
			else {
				mrThis.rRect.top = _lStart;
				mrThis.rRect.bottom = _lEnd;
			}
			if ( !mrThis.bContainsWidget && mrThis.u.pmlLayer ) {
				CalcRects( (*mrThis.u.pmlLayer), mrThis.rRect );
			}
		};
		for ( size_t I = _mlLayer.vRects.size(); I-- > _sFixed + 1; ) {
			const LONG lMin = static_cast<LONG>(lNear + m_iBarWidth * LONG( I ));
			LONG lStart = std::max( lMin, static_cast<LONG>(lHi - fDist( I )) );
			lStart = std::min( lStart, lHi );
			fPlace( I, lStart, lHi );
			lHi = lStart - m_iBarWidth;
		}
		for ( size_t I = 0; I < _sFixed; ++I ) {
			const LONG lMax = static_cast<LONG>(lHi - m_iBarWidth * LONG( _sFixed - I ));
			LONG lEnd = std::min( lMax, static_cast<LONG>(lLo + fDist( I )) );
			lEnd = std::max( lEnd, lLo );
			fPlace( I, lLo, lEnd );
			lLo = lEnd + m_iBarWidth;
		}
		fPlace( _sFixed, lLo, std::max( lLo, lHi ) );
	}

	/**
	 * Gets the smallest size, in the direction of a layer's split, that a rectangle holding the fixed (non-dockable) widget is
	 *	allowed to be given, so that docked widgets can never squeeze the fixed widget out of view.
	 *
	 * \param _mrRect The rectangle holding the fixed widget (directly or in its layers).
	 * \param _bVer True for the horizontal size (a LSW_ST_VER split), false for the vertical size.
	 * \param _lFixedMin The smallest size of the fixed widget itself.
	 * \return Returns the smallest size of the rectangle.
	 **/
	LONG CMultiSplitter::FixedMinExtent( const LSW_MS_RECT &_mrRect, bool _bVer, LONG _lFixedMin ) const {
		if ( _mrRect.bContainsWidget ) { return _lFixedMin; }
		if ( !_mrRect.u.pmlLayer ) { return 0; }
		const LSW_MS_LAYER & mlLayer = (*_mrRect.u.pmlLayer);
		for ( const auto & mrChild : mlLayer.vRects ) {
			if ( ContainsFixedWidget( mrChild ) ) {
				LONG lRet = FixedMinExtent( mrChild, _bVer, _lFixedMin );
				if ( (mlLayer.stSplitType == LSW_ST_VER) == _bVer && !mlLayer.vRects.empty() ) {
					lRet += LONG( m_iBarWidth ) * LONG( mlLayer.vRects.size() - 1 );
					for ( const auto & mrOther : mlLayer.vRects ) {
						if ( &mrOther != &mrChild ) { lRet += std::min<LONG>( std::max<LONG>( mrOther.iDist, 0 ), _lFixedMin / 4 ); }
					}
				}
				return lRet;
			}
		}
		return 0;
	}

	/**
	 * Determines whether a rectangle holds, directly or in its layers, a widget that is not dockable (the main content of the window).
	 *
	 * \param _mrRect The rectangle.
	 * \return Returns true if the rectangle holds a widget that is not dockable.
	 **/
	bool CMultiSplitter::ContainsFixedWidget( const LSW_MS_RECT &_mrRect ) {
		if ( _mrRect.bContainsWidget ) { return _mrRect.u.pqWidget && !_mrRect.u.pqWidget->IsDockable(); }
		if ( !_mrRect.u.pmlLayer ) { return false; }
		for ( const auto & mrChild : _mrRect.u.pmlLayer->vRects ) {
			if ( ContainsFixedWidget( mrChild ) ) { return true; }
		}
		return false;
	}

	// Calculates a single rectangle.
	LSW_RECT CMultiSplitter::CalcRect( LSW_MS_RECT &_mrRect, const LSW_RECT &_rRect, LSW_SPLIT_TYPE _stType, size_t _stTotalRectsInLayer, size_t _stRectIndexInLayer, INT _iDist ) {
		// If only 1 rectangle in the layer, the rectangle is the full size of the layer.
		if ( _stTotalRectsInLayer == 1 || _stRectIndexInLayer == _stTotalRectsInLayer - 1 ) {
			LSW_RECT rFull = _rRect;
			rFull.right = std::max( rFull.right, rFull.left );
			rFull.bottom = std::max( rFull.bottom, rFull.top );
			return rFull;
		}
		LSW_RECT rCopy = _rRect;
		
		// Otherwise the top-left coordinate is already correct.  Ensure there is a drag bar to the right or bottom.
		if ( _stType == LSW_ST_VER ) {
			// Based on how many rectangles are in the layer and which rectangle this is we can determine
			//	the max right value.  The drag bars have to be clamped into the control.
			
			if ( _mrRect.bLockToFar ) {
				LONG lMaxRight = static_cast<LONG>(_rRect.left + m_iBarWidth * ((_stTotalRectsInLayer - 1) - _stRectIndexInLayer));
				rCopy.left = std::max( lMaxRight, (rCopy.right - _iDist) );
				rCopy.left = std::min( rCopy.left, rCopy.right );
			}
			else {
				LONG lMaxRight = static_cast<LONG>(_rRect.right - m_iBarWidth * ((_stTotalRectsInLayer - 1) - _stRectIndexInLayer));
				rCopy.right = std::min( lMaxRight, (rCopy.left + _iDist) );
				rCopy.right = std::max( rCopy.left, rCopy.right );
			}
		}
		else {
			// Same but going down.			
			if ( _mrRect.bLockToFar ) {
				LONG lMaxBottom = static_cast<LONG>(_rRect.top + m_iBarWidth * ((_stTotalRectsInLayer - 1) - _stRectIndexInLayer));
				rCopy.top = std::max( lMaxBottom, (rCopy.bottom - _iDist) );
				rCopy.top = std::min( rCopy.top, rCopy.bottom );
			}
			else {
				LONG lMaxBottom = static_cast<LONG>(_rRect.bottom - m_iBarWidth * ((_stTotalRectsInLayer - 1) - _stRectIndexInLayer));
				rCopy.bottom = std::min( lMaxBottom, (rCopy.top + _iDist) );
				rCopy.bottom = std::max( rCopy.top, rCopy.bottom );
			}
		}
		return rCopy;
	}

	// Does the given attachment type work with the split type of a layer?
	bool CMultiSplitter::SplitTypeMatchesLayerDirection( LSW_ATTACH_TYPE _atType, LSW_MS_LAYER * _plLayer ) {
		if ( !_plLayer ) { return false; }						// A layer must be created with the given direction.
		if ( _plLayer->vRects.size() <= 1 ) { return true; }	// This layer can be made to go in any direction.
		if ( _plLayer->stSplitType == LSW_ST_HOR ) { return _atType == LSW_AT_TOP || _atType == LSW_AT_BOTTOM; }
		if ( _plLayer->stSplitType == LSW_ST_VER ) { return _atType == LSW_AT_LEFT || _atType == LSW_AT_RIGHT; }
		return false;
	}

	// Gets the layer and index of a bar being clicked.  If no bar was clicked, false is returned.
	bool CMultiSplitter::GetLayerAndBarBeingClicked( const POINT &_pClick, LSW_MS_LAYER * &_pmlLayer, size_t &_sIndex ) {
		if ( m_meRoot.u.pmlLayer && !m_meRoot.bContainsWidget ) {
			return GetLayerAndBarBeingClicked( _pClick, _pmlLayer, _sIndex, (*m_meRoot.u.pmlLayer) );
		}
		return false;
	}

	// Gets the layer and index of a bar being clicked.  If no bar was clicked, false is returned.
	bool CMultiSplitter::GetLayerAndBarBeingClicked( const POINT &_pClick, LSW_MS_LAYER * &_pmlLayer, size_t &_sIndex, LSW_MS_LAYER &_mlCheckLayer ) {
		// 2 or more sections on this layer.
		for ( size_t I = 0; I < _mlCheckLayer.vRects.size(); ++I ) {
			LSW_RECT rCheckRect = GetBarRect( _mlCheckLayer, I );

			if ( rCheckRect.PointIsIn_FullInclusive( _pClick ) ) {
				_pmlLayer = &_mlCheckLayer;
				_sIndex = I;
				return true;
			}

			if ( !_mlCheckLayer.vRects[I].bContainsWidget ) {
				bool bFound = GetLayerAndBarBeingClicked( _pClick, _pmlLayer, _sIndex, (*_mlCheckLayer.vRects[I].u.pmlLayer) );
				if ( bFound ) { return true; }
			}
		}
		return false;
	}

	// Gets the rectangle for a bar index on a given layer.
	LSW_RECT CMultiSplitter::GetBarRect( LSW_MS_LAYER &_mlLayer, size_t _sIndex ) const {
		LSW_RECT rRect;
		if ( _mlLayer.stSplitType == LSW_ST_HOR ) {
			// Horizontal bar.
			rRect.left = _mlLayer.vRects[_sIndex].rRect.left;
			rRect.top = _mlLayer.vRects[_sIndex].rRect.bottom;
			rRect.right = _mlLayer.vRects[_sIndex].rRect.right;
			rRect.bottom = rRect.top + m_iBarWidth;
		}
		else {
			// Vertical bar.
			rRect.left = _mlLayer.vRects[_sIndex].rRect.right;
			rRect.top = _mlLayer.vRects[_sIndex].rRect.top;
			rRect.right = rRect.left + m_iBarWidth;
			rRect.bottom = _mlLayer.vRects[_sIndex].rRect.bottom;
		}
		return rRect;
	}

	// WM_SIZE.
	CWidget::LSW_HANDLED CMultiSplitter::Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) {
		CalcRects();
		SizeGroups();
		LSW_HANDLED hRet = CWidget::Size( _wParam, _lWidth, _lHeight );
		ShowGroupSelections();
		return hRet;
	}

	// WM_LBUTTONDOWN.
	CWidget::LSW_HANDLED CMultiSplitter::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		// If we only have 0 or 1 child, do nothing.
		m_pmlDragLayer = nullptr;
		POINT pCurPos = { _pCursorPos.x, _pCursorPos.y };
		if ( GetLayerAndBarBeingClicked( pCurPos,
			m_pmlDragLayer, m_sDragBarIndex ) ) {
			m_pDragStart = pCurPos;
			for ( auto & mrRect : (*m_pmlDragLayer).vRects ) {
				mrRect.iDist = std::max<INT>( INT( (m_pmlDragLayer->stSplitType == LSW_ST_VER) ? mrRect.rRect.Width() : mrRect.rRect.Height() ), 0 );
			}

			DrawBar( pCurPos );
			::SetCapture( Wnd() );
		}
		return LSW_H_CONTINUE;
	}

	// WM_MOUSEMOVE.
	CWidget::LSW_HANDLED CMultiSplitter::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		m_pLastMouseMove = { _pCursorPos.x, _pCursorPos.y };
		m_bSetCursorToggle = true;
		if ( m_pmlDragLayer ) {
			POINT pCurPos = m_pLastMouseMove;
			DrawBar( m_pLastPoint );
			DrawBar( pCurPos );
		}

		return LSW_H_CONTINUE;
	}

	// WM_LBUTTONUP.
	CWidget::LSW_HANDLED CMultiSplitter::LButtonUp( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		if ( m_pmlDragLayer ) {
			lsw::CWidget::LSW_SETREDRAW srRedraw( this, false, true, RDW_INVALIDATE |
				RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN );
			DrawBar( m_pLastPoint );
			POINT pCurPos = { _pCursorPos.x, _pCursorPos.y };

			if ( m_pmlDragLayer->stSplitType == LSW_ST_HOR ) {
				//m_pmlDragLayer->vRects[m_sDragBarIndex].iDist = GetNewBarY( pCurPos );
				(*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist = std::max( (*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist + GetBarYDelta( pCurPos ), 0 );
				if ( ++m_sDragBarIndex < (*m_pmlDragLayer).vRects.size() ) {
					(*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist = std::max( (*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist - GetBarYDelta( pCurPos ), 0 );
				}
			}
			else {
				//m_pmlDragLayer->vRects[m_sDragBarIndex].iDist = GetNewBarX( pCurPos );
				(*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist = std::max( (*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist + GetBarXDelta( pCurPos ), 0 );
				if ( ++m_sDragBarIndex < (*m_pmlDragLayer).vRects.size() ) {
					(*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist = std::max( (*m_pmlDragLayer).vRects[m_sDragBarIndex].iDist - GetBarXDelta( pCurPos ), 0 );
				}
			}
			CalcRects();
			SizeAttachments();
			if ( m_vGroups.size() ) { ForceSizeUpdate(); }

			m_pmlDragLayer = nullptr;
		}
		
		::ReleaseCapture();
		return LSW_H_CONTINUE;
	}

	// WM_SETCURSOR.
	CWidget::LSW_HANDLED CMultiSplitter::SetCursor( CWidget * /*_pwControl*/, WORD /*_wHitTest*/, WORD /*_wIdent*/ ) {
		HCURSOR hCursor = m_bShowCursor ? ::LoadCursorW( NULL, IDC_ARROW ) : NULL;
		if ( m_bSetCursorToggle ) {
			LSW_MS_LAYER * pmlDragLayer = nullptr;
			size_t sDragBarIdx;
			if ( GetLayerAndBarBeingClicked( m_pLastMouseMove,
				pmlDragLayer, sDragBarIdx ) ) {
				switch ( pmlDragLayer->stSplitType ) {
					case LSW_ST_HOR : {
						hCursor = ::LoadCursor( NULL, IDC_SIZENS );
						break;
					}
					case LSW_ST_VER : {
						hCursor = ::LoadCursor( NULL, IDC_SIZEWE );
						break;
					}
				}
			}
		}
		::SetCursor( hCursor );
		m_bSetCursorToggle = false;
		return LSW_H_CONTINUE;
	}

	// Size all attachments.
	void CMultiSplitter::SizeAttachments() const {
		for ( size_t I = 0; I < m_vLayers.size(); ++I ) {
			for ( size_t J = 0; J < m_vLayers[I]->vRects.size(); ++J ) {
				if ( m_vLayers[I]->vRects[J].bContainsWidget && m_vLayers[I]->vRects[J].u.pqWidget ) {
					::SetWindowPos( m_vLayers[I]->vRects[J].u.pqWidget->Wnd(), NULL,
						m_vLayers[I]->vRects[J].rRect.left,
						m_vLayers[I]->vRects[J].rRect.top,
						m_vLayers[I]->vRects[J].rRect.Width(),
						m_vLayers[I]->vRects[J].rRect.Height(),
						SWP_NOACTIVATE | SWP_NOZORDER | SWP_DRAWFRAME | SWP_NOSENDCHANGING );
				}
			}
		}
	}

	// Given a layer, index, side, and size (as a suggestion), generate a center point and a possible docking rectangle for the given side.
	void CMultiSplitter::GenerateCenterPointAndAttachmentRect( const LSW_MS_LAYER &_mlLayer, size_t _sIndex, LSW_ATTACH_TYPE _atAttachType, INT _iSizeSuggestion,
		POINT &_pCenterPoint, LSW_RECT &_rAttachRect ) {
		return GenerateCenterPointAndAttachmentRect( _mlLayer.rRect, _mlLayer.vRects[_sIndex].rRect, _mlLayer.vRects[_sIndex].iDist, _atAttachType, _iSizeSuggestion,
		_pCenterPoint, _rAttachRect );
	}

	// Given a layer, index, side, and size (as a suggestion), generate a center point and a possible docking rectangle for the given side.
	void CMultiSplitter::GenerateCenterPointAndAttachmentRect( const LSW_RECT &_rLayerRect, const LSW_RECT &_rRect, INT _iDist, LSW_ATTACH_TYPE _atAttachType, INT _iSizeSuggestion,
		POINT &_pCenterPoint, LSW_RECT &_rAttachRect ) {
		switch ( _atAttachType ) {
			case LSW_AT_LEFT : {
				_rAttachRect.left = _rAttachRect.right = _rRect.left;
				_rAttachRect.top = _rRect.top;
				_rAttachRect.bottom = _rRect.bottom;
				_pCenterPoint = _rAttachRect.Center();
				LONG lAdjust = std::min( _iSizeSuggestion, _iDist );
				_rAttachRect.right += lAdjust;
				break;
			}
			case LSW_AT_RIGHT : {
				_rAttachRect.left = _rAttachRect.right = _rRect.right;
				_rAttachRect.top = _rRect.top;
				_rAttachRect.bottom = _rRect.bottom;
				_pCenterPoint = _rAttachRect.Center();
				_rAttachRect.right = std::min( _rAttachRect.left + _iSizeSuggestion, _rLayerRect.right );
				_rAttachRect.left = std::max( 0L, _rAttachRect.right - _iSizeSuggestion );
				break;
			}
			case LSW_AT_TOP : {
				_rAttachRect.top = _rAttachRect.bottom = _rRect.top;
				_rAttachRect.left = _rRect.left;
				_rAttachRect.right = _rRect.right;
				_pCenterPoint = _rAttachRect.Center();
				LONG lAdjust = std::min( _iSizeSuggestion, _iDist );
				_rAttachRect.bottom += lAdjust;
				break;
			}
			case LSW_AT_BOTTOM : {
				_rAttachRect.top = _rAttachRect.bottom = _rRect.bottom;
				_rAttachRect.left = _rRect.left;
				_rAttachRect.right = _rRect.right;
				_pCenterPoint = _rAttachRect.Center();
				_rAttachRect.bottom = std::min( _rAttachRect.top + _iSizeSuggestion, _rLayerRect.bottom );
				_rAttachRect.top = std::max( 0L, _rAttachRect.bottom - _iSizeSuggestion );
				break;
			}
		}
	}

	// Given a point, an LSW_DT_ATTACH structure is filled that another control could use to
	//	add a control into this splitter.  Also returned is a rectangle that can be used to
	//	draw an attach point during a drag operation.
	// In other words, a user drags a dockable control over this multi-splitter and this tells
	//	it where it can add the control and gives it a rectangle to draw.
	// The distance from the given point to the attachment point is returned.  This is always
	//	the distance to the closest attachment point, and the caller can use this to decide if
	//	attaching a control is possible.  Whatever control is being dragged should be dragged
	//	close enough to an attachment point for attachment to be possible.
	LONG CMultiSplitter::GetAttachPoint( const POINT &_pPoint, LSW_DT_ATTACH &_maAttach, LSW_RECT &_rAttachRect,
		const LSW_MS_LAYER &_mlLayer, INT _iSizeSuggestion ) {
		LONG lWinDist = LONG_MAX;
		static const LSW_ATTACH_TYPE atAttaches[] = {
			LSW_AT_LEFT,
			LSW_AT_RIGHT,
			LSW_AT_TOP,
			LSW_AT_BOTTOM,
		};
		for ( size_t I = 0; I < _mlLayer.vRects.size(); ++I ) {
			for ( size_t J = 0; J < LSW_ELEMENTS( atAttaches ); ++J ) {
				LSW_DT_ATTACH maAttach;
				LSW_RECT rAttachRectTemp;
				LONG lDist = GetAttachPoint( _pPoint, maAttach, rAttachRectTemp,
					_mlLayer, I, atAttaches[J], _iSizeSuggestion );
				if ( lDist < lWinDist ) {
					lWinDist = lDist;
					_maAttach = maAttach;
					_rAttachRect = rAttachRectTemp;
				}
			}
			{
				LSW_DT_ATTACH maAttach;
				LSW_RECT rAttachRectTemp;
				LONG lDist = GetTabAttachPoint( _pPoint, maAttach, rAttachRectTemp, _mlLayer.vRects[I] );
				if ( lDist < lWinDist ) {
					lWinDist = lDist;
					_maAttach = maAttach;
					_rAttachRect = rAttachRectTemp;
				}
			}
			if ( !_mlLayer.vRects[I].bContainsWidget && _mlLayer.vRects[I].u.pmlLayer ) {
				LSW_DT_ATTACH maAttach;
				LSW_RECT rAttachRectTemp;
				LONG lDist = GetAttachPoint( _pPoint, maAttach, rAttachRectTemp,
					(*_mlLayer.vRects[I].u.pmlLayer), _iSizeSuggestion );
				if ( lDist < lWinDist ) {
					lWinDist = lDist;
					_maAttach = maAttach;
					_rAttachRect = rAttachRectTemp;
				}
			}
		}
		return lWinDist;
	}

	// Given a point, an LSW_DT_ATTACH structure is filled that another control could use to
	//	add a control into this splitter.  Also returned is a rectangle that can be used to
	//	draw an attach point during a drag operation.
	// In other words, a user drags a dockable control over this multi-splitter and this tells
	//	it where it can add the control and gives it a rectangle to draw.
	// The distance from the given point to the attachment point is returned.  This is always
	//	the distance to the closest attachment point, and the caller can use this to decide if
	//	attaching a control is possible.  Whatever control is being dragged should be dragged
	//	close enough to an attachment point for attachment to be possible.
	LONG CMultiSplitter::GetAttachPoint( const POINT &_pPoint, LSW_DT_ATTACH &_maAttach, LSW_RECT &_rAttachRect,
		const LSW_MS_LAYER &_mlLayer, size_t _sIndex, LSW_ATTACH_TYPE _atAttachType, INT _iSizeSuggestion ) {
		return GetAttachPoint( _pPoint, _maAttach, _rAttachRect,
			_mlLayer.rRect, _mlLayer.vRects[_sIndex].rRect, _mlLayer.vRects[_sIndex].iDist, _mlLayer.vRects[_sIndex].dwId,
			_atAttachType, _iSizeSuggestion );
	}

	// Given a point, an LSW_DT_ATTACH structure is filled that another control could use to
	//	add a control into this splitter.  Also returned is a rectangle that can be used to
	//	draw an attach point during a drag operation.
	// In other words, a user drags a dockable control over this multi-splitter and this tells
	//	it where it can add the control and gives it a rectangle to draw.
	// The distance from the given point to the attachment point is returned.  This is always
	//	the distance to the closest attachment point, and the caller can use this to decide if
	//	attaching a control is possible.  Whatever control is being dragged should be dragged
	//	close enough to an attachment point for attachment to be possible.
	LONG CMultiSplitter::GetAttachPoint( const POINT &_pPoint, LSW_DT_ATTACH &_maAttach, LSW_RECT &_rAttachRect,
		const LSW_RECT &_rLayerRect, const LSW_RECT &_rRect, INT _iDist, DWORD _dwId, LSW_ATTACH_TYPE _atAttachType, INT _iSizeSuggestion ) {
		POINT pCenterPoint;
		GenerateCenterPointAndAttachmentRect( _rLayerRect, _rRect, _iDist, _atAttachType, _iSizeSuggestion,
			pCenterPoint, _rAttachRect );
		_maAttach.atAttachTo = _atAttachType;
		_maAttach.dwId = _dwId;
		_maAttach.pwWidget = nullptr;
		LONG lX = _pPoint.x - pCenterPoint.x;
		LONG lY = _pPoint.y - pCenterPoint.y;
		return lX * lX + lY * lY;
	}

	// Gets the parent layer given a layer pointer.
	CMultiSplitter::LSW_MS_LAYER * CMultiSplitter::GetParentLayer( LSW_MS_LAYER * _pmlLayer, size_t &_sindex ) {
		if ( !m_meRoot.bContainsWidget && m_meRoot.u.pmlLayer ) {
			return GetParentLayerRecursive( m_meRoot.u.pmlLayer, _pmlLayer, _sindex );
		}
		return nullptr;
	}

	// Gets the parent layer given a layer pointer.
	CMultiSplitter::LSW_MS_LAYER * CMultiSplitter::GetParentLayerRecursive( LSW_MS_LAYER * _pmlCheckLayer, LSW_MS_LAYER * _pmlLayer, size_t &_sindex ) {
		for ( size_t I = 0; I < _pmlCheckLayer->vRects.size(); ++I ) {
			if ( !_pmlCheckLayer->vRects[I].bContainsWidget && _pmlCheckLayer->vRects[I].u.pmlLayer ) {
				if ( _pmlCheckLayer->vRects[I].u.pmlLayer == _pmlLayer ) {
					_sindex = I;
					return _pmlCheckLayer;
				}
				LSW_MS_LAYER * pmlTemp = GetParentLayerRecursive( _pmlCheckLayer->vRects[I].u.pmlLayer, _pmlLayer, _sindex );
				if ( pmlTemp ) {
					return pmlTemp;
				}
			}
		}
		return nullptr;
	}

	// Attach a widget to the given root.
	bool CMultiSplitter::Attach( const LSW_DT_ATTACH &_maAttach, LSW_MS_RECT &_mrRoot ) {
 		if ( !_maAttach.pwWidget ) { return false; }
		LSW_MS_LAYER_SEARCH mlsSer;
		if ( !FindRectById( _maAttach.dwId, mlsSer, _mrRoot ) ) { return false; }
		if ( _maAttach.atAttachTo == LSW_AT_TAB ) { return AttachAsTab( _maAttach, (*mlsSer.pmrRect) ); }


		// If adding it in the same direction as what is already on the container (or
		//	if the container has 0 or 1 items and thus has no direction yet), add it to
		//	the container array.
		bool bCanAddToExistingContainer = SplitTypeMatchesLayerDirection( _maAttach.atAttachTo, mlsSer.pmlLayer );

		if ( !bCanAddToExistingContainer ) {
			mlsSer.pmlLayer = AddLayer( (*mlsSer.pmrRect), _maAttach.pwWidget );
			if ( !mlsSer.pmlLayer ) {
				// The rectangle pointed to nothing, so the widget was just added to it and nothing
				//	else needs to be done.  This happens on the root rectangle the first time a
				//	widget is added.
				return true;
			}
			// Otherwise mlsSer.pmlLayer points to the layer that was just added.
			mlsSer.sIndex = 0;
		}

		// If added to the top or left, insert before the current index.
		size_t sInsertIdx = mlsSer.sIndex;
		LSW_MS_RECT rTemp;
		rTemp.iDist = 200;

		// The call to SplitTypeMatchesLayerDirection() ensures that the current type of splitter is either
		//	"either one" or the same as what we st below.
		// If it is "either one" then it will be set properly below, and if it is already set to a direction
		//	then the below code keeps it on the same direction.
		// It's easier to redundantly set it here than to check for special cases.
		if ( _maAttach.atAttachTo == LSW_AT_LEFT || _maAttach.atAttachTo == LSW_AT_RIGHT ) {
			mlsSer.pmlLayer->stSplitType = LSW_ST_VER;
			if ( _maAttach.pwWidget->IsDockable() ) {
				rTemp.iDist = static_cast<CDockable *>(_maAttach.pwWidget)->PreferredDockWidth();
			}
		}
		else {
			mlsSer.pmlLayer->stSplitType = LSW_ST_HOR;
			if ( _maAttach.pwWidget->IsDockable() ) {
				rTemp.iDist = static_cast<CDockable *>(_maAttach.pwWidget)->PreferredDockHeight();
			}
		}
		
		if ( _maAttach.atAttachTo == LSW_AT_BOTTOM || _maAttach.atAttachTo == LSW_AT_RIGHT ) {
			// If added to the bottom or right, insert after the current index.
			++sInsertIdx;
			rTemp.bLockToFar = TRUE;
		}
		else {
			rTemp.bLockToFar = FALSE;
		}
		
		rTemp.dwId = ++m_dwIds;
		rTemp.bContainsWidget = TRUE;
		
		
		rTemp.u.pqWidget = _maAttach.pwWidget;
		mlsSer.pmlLayer->vRects.insert( mlsSer.pmlLayer->vRects.begin() + sInsertIdx, rTemp );

		CalcRects();
		return true;
	}

	// Detaches a widget from the given root given its ID.
	bool CMultiSplitter::Detach( WORD _wId, LSW_MS_RECT &_mrRoot ) {
		const bool bResize = !m_bDestroying && !(Parent() && Parent()->InDestructor());
		if ( &_mrRoot == &m_meRoot && RemoveFromGroup( _wId ) ) {
			if ( bResize ) {
				CalcRects();
				SizeGroups();
				ForceSizeUpdate();
			}
			return true;
		}
		if ( !DetachFromTree( _wId, _mrRoot, m_vLayers ) ) { return false; }
		if ( bResize ) {
			CalcRects();
			ForceSizeUpdate();
		}
		return true;
	}

	/**
	 * Detaches a widget from a layout tree given its ID.  Used both for the actual layout and for the copy used for drag
	 *	previews, so that the copy always ends up exactly as the actual layout will.  Rectangles are not recalculated.
	 *
	 * \param _wId The ID of the widget to detach.
	 * \param _mrRoot The root of the tree.
	 * \param _vLayers All of the layers in the tree.  Layers removed from the tree are deleted and removed from this list.
	 * \return Returns true if the widget was found and detached.
	 **/
	bool CMultiSplitter::DetachFromTree( WORD _wId, LSW_MS_RECT &_mrRoot, std::vector<LSW_MS_LAYER *> &_vLayers ) {
		if ( _mrRoot.bContainsWidget && _mrRoot.u.pqWidget ) {
			if ( _mrRoot.u.pqWidget->Id() == _wId ) {
				// It is just the root node and nothing else.
				_mrRoot.bContainsWidget = FALSE;
				_mrRoot.u.pqWidget = nullptr;
				return true;
			}
		}
		if ( !_mrRoot.bContainsWidget && _mrRoot.u.pmlLayer ) {
			LSW_MS_DETACH mdDetachInfo;
			GetDetachmentInfo( _wId, mdDetachInfo, (*_mrRoot.u.pmlLayer) );
			if ( mdDetachInfo.pmlLayer ) {
				// Something was found.
				mdDetachInfo.pmlLayer->vRects.erase( mdDetachInfo.pmlLayer->vRects.begin() + mdDetachInfo.sIndex );
				NormalizeTree( _mrRoot, _vLayers );
				PruneLayers( _mrRoot, _vLayers );
				return true;
			}
		}
		
		return false;
	}

	/**
	 * Removes empty layers from a layout tree and replaces each layer that holds only one rectangle with what that rectangle
	 *	holds, so that no part of the splitter is ever left showing nothing.  Layers taken out of the tree are deleted.
	 *
	 * \param _mrRoot The root of the tree.
	 * \param _vLayers All of the layers in the tree.
	 **/
	void CMultiSplitter::NormalizeTree( LSW_MS_RECT &_mrRoot, std::vector<LSW_MS_LAYER *> &_vLayers ) {
		if ( _mrRoot.bContainsWidget || !_mrRoot.u.pmlLayer ) { return; }
		LSW_MS_LAYER * pmlRoot = _mrRoot.u.pmlLayer;
		for ( size_t I = pmlRoot->vRects.size(); I--; ) {
			if ( !NormalizeRect( pmlRoot->vRects[I], _vLayers ) ) {
				pmlRoot->vRects.erase( pmlRoot->vRects.begin() + I );
			}
		}
		if ( pmlRoot->vRects.empty() ) {
			_mrRoot.u.pmlLayer = nullptr;
			DeleteLayer( pmlRoot, _vLayers );
		}
		else if ( pmlRoot->vRects.size() == 1 && !pmlRoot->vRects[0].bContainsWidget && pmlRoot->vRects[0].u.pmlLayer ) {
			_mrRoot.u.pmlLayer = pmlRoot->vRects[0].u.pmlLayer;
			pmlRoot->vRects.clear();
			DeleteLayer( pmlRoot, _vLayers );
		}
	}

	/**
	 * Normalizes a rectangle that is not the root (see NormalizeTree()).
	 *
	 * \param _mrRect The rectangle.
	 * \param _vLayers All of the layers in the tree.
	 * \return Returns false if the rectangle is left holding nothing and must be removed from its layer.
	 **/
	bool CMultiSplitter::NormalizeRect( LSW_MS_RECT &_mrRect, std::vector<LSW_MS_LAYER *> &_vLayers ) {
		if ( _mrRect.bContainsWidget ) { return _mrRect.u.pqWidget != nullptr; }
		LSW_MS_LAYER * pmlLayer = _mrRect.u.pmlLayer;
		if ( !pmlLayer ) { return false; }
		for ( size_t I = pmlLayer->vRects.size(); I--; ) {
			if ( !NormalizeRect( pmlLayer->vRects[I], _vLayers ) ) {
				pmlLayer->vRects.erase( pmlLayer->vRects.begin() + I );
			}
		}
		if ( pmlLayer->vRects.empty() ) {
			_mrRect.u.pmlLayer = nullptr;
			DeleteLayer( pmlLayer, _vLayers );
			return false;
		}
		if ( pmlLayer->vRects.size() == 1 ) {
			const LSW_MS_RECT mrOnly = pmlLayer->vRects[0];
			_mrRect.bContainsWidget = mrOnly.bContainsWidget;
			if ( mrOnly.bContainsWidget ) { _mrRect.u.pqWidget = mrOnly.u.pqWidget; }
			else { _mrRect.u.pmlLayer = mrOnly.u.pmlLayer; }
			pmlLayer->vRects.clear();
			DeleteLayer( pmlLayer, _vLayers );
		}
		return true;
	}

	/**
	 * Removes a layer from a list of layers and deletes it.
	 *
	 * \param _pmlLayer The layer.
	 * \param _vLayers The list of layers.
	 **/
	void CMultiSplitter::DeleteLayer( LSW_MS_LAYER * _pmlLayer, std::vector<LSW_MS_LAYER *> &_vLayers ) {
		if ( !_pmlLayer ) { return; }
		for ( size_t I = _vLayers.size(); I--; ) {
			if ( _vLayers[I] == _pmlLayer ) {
				_vLayers.erase( _vLayers.begin() + I );
			}
		}
		delete _pmlLayer;
	}

	/**
	 * Deletes every layer in a list of layers that cannot be reached from the root of its tree.
	 *
	 * \param _mrRoot The root of the tree.
	 * \param _vLayers The list of layers.
	 **/
	void CMultiSplitter::PruneLayers( const LSW_MS_RECT &_mrRoot, std::vector<LSW_MS_LAYER *> &_vLayers ) {
		std::vector<const LSW_MS_LAYER *> vReached;
		try {
			if ( !_mrRoot.bContainsWidget && _mrRoot.u.pmlLayer ) { GatherLayers( _mrRoot.u.pmlLayer, vReached ); }
		}
		catch ( ... ) { return; }
		for ( size_t I = _vLayers.size(); I--; ) {
			if ( std::find( vReached.begin(), vReached.end(), _vLayers[I] ) == vReached.end() ) {
				LSW_MS_LAYER * pmlTemp = _vLayers[I];
				_vLayers.erase( _vLayers.begin() + I );
				delete pmlTemp;
			}
		}
	}

	/**
	 * Adds a layer and every layer under it to a list.
	 *
	 * \param _pmlLayer The layer.
	 * \param _vReached The list.
	 **/
	void CMultiSplitter::GatherLayers( const LSW_MS_LAYER * _pmlLayer, std::vector<const LSW_MS_LAYER *> &_vReached ) {
		if ( !_pmlLayer ) { return; }
		if ( std::find( _vReached.begin(), _vReached.end(), _pmlLayer ) != _vReached.end() ) { return; }
		_vReached.push_back( _pmlLayer );
		for ( const auto & mrRect : _pmlLayer->vRects ) {
			if ( !mrRect.bContainsWidget && mrRect.u.pmlLayer ) { GatherLayers( mrRect.u.pmlLayer, _vReached ); }
		}
	}

	/**
	 * Makes a deep copy of a layer and all of the layers under it.
	 *
	 * \param _mlSrc The layer to copy.
	 * \param _vLayers Receives every layer created (they belong to the caller even if the copy fails).
	 * \return Returns the copy of _mlSrc, or nullptr on failure.
	 **/
	CMultiSplitter::LSW_MS_LAYER * CMultiSplitter::CloneLayer( const LSW_MS_LAYER &_mlSrc, std::vector<LSW_MS_LAYER *> &_vLayers ) {
		try {
			LSW_MS_LAYER * pmlNew = new( std::nothrow ) LSW_MS_LAYER( _mlSrc );
			if ( !pmlNew ) { return nullptr; }
			try {
				_vLayers.push_back( pmlNew );
			}
			catch ( ... ) {
				delete pmlNew;
				return nullptr;
			}
			// The rectangles were copied but still point to the source's layers.
			for ( size_t I = 0; I < pmlNew->vRects.size(); ++I ) {
				if ( !pmlNew->vRects[I].bContainsWidget && pmlNew->vRects[I].u.pmlLayer ) {
					pmlNew->vRects[I].u.pmlLayer = CloneLayer( (*pmlNew->vRects[I].u.pmlLayer), _vLayers );
					if ( !pmlNew->vRects[I].u.pmlLayer ) { return nullptr; }
				}
			}
			return pmlNew;
		}
		catch ( ... ) { return nullptr; }
	}

	/**
	 * Copies the layer tree with a widget removed so that it can be dragged elsewhere (into m_meDragRootCopy and
	 *	m_vDragLayersCopy), and calculates the rectangles of the copy.
	 *
	 * \param _pwDragging The widget being dragged.  If it is not attached here, the copy is the same as the actual layout.
	 * \return Returns true if the copy was made.
	 **/
	bool CMultiSplitter::CopyLayerTreeForDrag( const CWidget * _pwDragging ) {
		m_meDragRootCopy = m_meRoot;
		if ( !m_meRoot.bContainsWidget && m_meRoot.u.pmlLayer ) {
			m_meDragRootCopy.u.pmlLayer = CloneLayer( (*m_meRoot.u.pmlLayer), m_vDragLayersCopy );
			if ( !m_meDragRootCopy.u.pmlLayer ) { return false; }
		}

		// Detach it exactly as Detach() will (layers emptied by it are removed, single-layer layers are collapsed, etc.)
		//	so that the IDs of the rectangles in the copy match the IDs they will have in the actual layout.
		if ( _pwDragging ) {
			DetachFromTree( _pwDragging->Id(), m_meDragRootCopy, m_vDragLayersCopy );
		}

		::GetClientRect( Wnd(), &m_meDragRootCopy.rRect );
		if ( !m_meDragRootCopy.bContainsWidget && m_meDragRootCopy.u.pmlLayer ) {
			CalcRects( (*m_meDragRootCopy.u.pmlLayer), m_meDragRootCopy.rRect );
		}
		return true;
	}

	/**
	 * Brings a docked widget to the front: if it is in a group of tabbed dockables, its tab is selected.
	 *
	 * \param _pwWidget The widget.
	 * \return Returns true if the widget is docked here.
	 **/
	bool CMultiSplitter::SelectDocked( const CWidget * _pwWidget ) {
		if ( !_pwWidget ) { return false; }
		size_t sMember;
		const size_t sGroup = FindGroupOfMember( WORD( _pwWidget->Id() ), sMember );
		if ( sGroup != SIZE_MAX && m_vGroups[sGroup].vMembers[sMember] == _pwWidget ) {
			m_vGroups[sGroup].ptTab->SetCurSel( int( sMember ) );
			return true;
		}
		return FindCellByWidget( _pwWidget, m_meRoot ) != nullptr;
	}

	/**
	 * Gets the ID of the rectangle that holds a docked widget (or the group of tabbed dockables that holds it).  Another
	 *	dockable can be docked next to it or, with LSW_AT_TAB, tabbed with it.
	 *
	 * \param _pwWidget The widget.
	 * \param _dwId Receives the ID of the rectangle.
	 * \return Returns true if the widget is docked here.
	 **/
	bool CMultiSplitter::CellIdOf( const CWidget * _pwWidget, DWORD &_dwId ) {
		if ( !_pwWidget ) { return false; }
		const CWidget * pwHolder = _pwWidget;
		size_t sMember;
		const size_t sGroup = FindGroupOfMember( WORD( _pwWidget->Id() ), sMember );
		if ( sGroup != SIZE_MAX && m_vGroups[sGroup].vMembers[sMember] == _pwWidget ) { pwHolder = m_vGroups[sGroup].ptTab; }
		const LSW_MS_RECT * pmrCell = FindCellByWidget( pwHolder, m_meRoot );
		if ( !pmrCell ) { return false; }
		_dwId = pmrCell->dwId;
		return true;
	}

	/**
	 * Notified when the selected tab of a tab control changes.  Changes in the tabs of groups of docked widgets are handled here
	 *	and not passed on.
	 *
	 * \param _pwTab The tab control.
	 * \param _iTab The selected tab.
	 * \param _lpnHdr The notification header.
	 **/
	void CMultiSplitter::TabSelChanged( CWidget * _pwTab, int _iTab, LPNMHDR _lpnHdr ) {
		// CWidget already showed the selected page (CTab::SetCurSel()).
		if ( FindGroup( _pwTab ) != SIZE_MAX ) { return; }
		CWidget::TabSelChanged( _pwTab, _iTab, _lpnHdr );
	}

	/**
	 * Determines whether widgets can be docked over a widget as tabs (it is a dockable or a group of them).
	 *
	 * \param _pwWidget The widget in a rectangle.
	 * \return Returns true if a dockable can be tabbed over it.
	 **/
	bool CMultiSplitter::CanTabOnto( const CWidget * _pwWidget ) const {
		if ( !_pwWidget ) { return false; }
		return _pwWidget->IsDockable() || FindGroup( _pwWidget ) != SIZE_MAX;
	}

	/**
	 * Gets the attachment point for docking over the widget in a rectangle as a tab.
	 *
	 * \param _pPoint The point (client coordinates).
	 * \param _maAttach Receives the attachment.
	 * \param _rAttachRect Receives the rectangle to draw (client coordinates).
	 * \param _mrRect The rectangle.
	 * \return Returns the squared distance from the point to the center of the rectangle, or LONG_MAX if nothing can be tabbed
	 *	there.
	 **/
	LONG CMultiSplitter::GetTabAttachPoint( const POINT &_pPoint, LSW_DT_ATTACH &_maAttach, LSW_RECT &_rAttachRect,
		const LSW_MS_RECT &_mrRect ) const {
		if ( !_mrRect.bContainsWidget || !CanTabOnto( _mrRect.u.pqWidget ) ) { return LONG_MAX; }
		_rAttachRect = _mrRect.rRect;
		_maAttach.atAttachTo = LSW_AT_TAB;
		_maAttach.dwId = _mrRect.dwId;
		_maAttach.pwWidget = nullptr;
		const POINT pCenter = _rAttachRect.Center();
		const LONG lX = _pPoint.x - pCenter.x;
		const LONG lY = _pPoint.y - pCenter.y;
		return lX * lX + lY * lY;
	}

	/**
	 * Docks a widget over the widget in a rectangle, making a group if there is not one there yet.
	 *
	 * \param _maAttach The attachment (LSW_AT_TAB).
	 * \param _mrRect The rectangle.
	 * \return Returns true if the widget was docked.
	 **/
	bool CMultiSplitter::AttachAsTab( const LSW_DT_ATTACH &_maAttach, LSW_MS_RECT &_mrRect ) {
		if ( !_maAttach.pwWidget || !_mrRect.bContainsWidget || !_mrRect.u.pqWidget ) { return false; }
		if ( _mrRect.u.pqWidget == _maAttach.pwWidget ) { return false; }
		size_t sGroup = FindGroup( _mrRect.u.pqWidget );
		if ( sGroup != SIZE_MAX && std::find( m_vGroups[sGroup].vMembers.begin(), m_vGroups[sGroup].vMembers.end(), _maAttach.pwWidget ) != m_vGroups[sGroup].vMembers.end() ) { return false; }
		if ( sGroup == SIZE_MAX ) {
			if ( !_mrRect.u.pqWidget->IsDockable() ) { return false; }
			sGroup = CreateGroup();
			if ( sGroup == SIZE_MAX ) { return false; }
			CWidget * pwFirst = _mrRect.u.pqWidget;
			_mrRect.u.pqWidget = m_vGroups[sGroup].ptTab;
			if ( !AddToGroup( sGroup, pwFirst ) ) {
				_mrRect.u.pqWidget = pwFirst;
				CTab * ptTab = m_vGroups[sGroup].ptTab;
				m_vGroups.erase( m_vGroups.begin() + sGroup );
				delete ptTab;
				return false;
			}
		}
		if ( !AddToGroup( sGroup, _maAttach.pwWidget ) ) { return false; }
		CalcRects();
		SizeGroups();
		return true;
	}

	/**
	 * Finds the group whose tab control is a widget.
	 *
	 * \param _pwTab The widget.
	 * \return Returns the index of the group, or SIZE_MAX.
	 **/
	size_t CMultiSplitter::FindGroup( const CWidget * _pwTab ) const {
		if ( !_pwTab ) { return SIZE_MAX; }
		for ( size_t I = 0; I < m_vGroups.size(); ++I ) {
			if ( static_cast<const CWidget *>(m_vGroups[I].ptTab) == _pwTab ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Finds the group that contains a widget.
	 *
	 * \param _wId The ID of the widget.
	 * \param _sMember Receives the index of the widget in the group.
	 * \return Returns the index of the group, or SIZE_MAX.
	 **/
	size_t CMultiSplitter::FindGroupOfMember( WORD _wId, size_t &_sMember ) const {
		for ( size_t I = 0; I < m_vGroups.size(); ++I ) {
			for ( size_t J = 0; J < m_vGroups[I].vMembers.size(); ++J ) {
				if ( m_vGroups[I].vMembers[J] && WORD( m_vGroups[I].vMembers[J]->Id() ) == _wId ) {
					_sMember = J;
					return I;
				}
			}
		}
		return SIZE_MAX;
	}

	/**
	 * Creates an empty group (with its tab control).
	 *
	 * \return Returns the index of the new group, or SIZE_MAX on failure.
	 **/
	size_t CMultiSplitter::CreateGroup() {
		CLayoutManager * plmLayout = CBase::LayoutManager();
		if ( !plmLayout ) { return SIZE_MAX; }
		try {
			LSW_WIDGET_LAYOUT wlLayout = {};
			wlLayout.ltType = LSW_LT_TAB;
			wlLayout.wId = m_wNextGroupId++;
			if ( m_wNextGroupId < 0xF000 ) { m_wNextGroupId = 0xF000; }
			wlLayout.lpwcClass = WC_TABCONTROLW;
			wlLayout.bEnabled = TRUE;
			wlLayout.dwWidth = 1;
			wlLayout.dwHeight = 1;
			wlLayout.dwStyle = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_HOTTRACK | TCS_FOCUSNEVER;
			CTab * ptTab = static_cast<CTab *>(plmLayout->CreateWidget( wlLayout, this, true, NULL, 0 ));
			if ( !ptTab ) { return SIZE_MAX; }
			ptTab->InitControl( ptTab->Wnd() );
			::SendMessageW( ptTab->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(CBase::MessageBoxFont()), FALSE );
			ptTab->SetShowCloseBoxes( false );
			::SetWindowPos( ptTab->Wnd(), HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );

			LSW_MS_GROUP mgGroup;
			mgGroup.ptTab = ptTab;
			try {
				m_vGroups.push_back( mgGroup );
			}
			catch ( ... ) {
				delete ptTab;
				return SIZE_MAX;
			}
			return m_vGroups.size() - 1;
		}
		catch ( ... ) { return SIZE_MAX; }
	}

	/**
	 * Adds a widget to a group and shows it.
	 *
	 * \param _sGroup The index of the group.
	 * \param _pwWidget The widget.
	 * \return Returns true if it was added.
	 **/
	bool CMultiSplitter::AddToGroup( size_t _sGroup, CWidget * _pwWidget ) {
		if ( _sGroup >= m_vGroups.size() || !_pwWidget ) { return false; }
		LSW_MS_GROUP & mgGroup = m_vGroups[_sGroup];
		try {
			mgGroup.vMembers.push_back( _pwWidget );
		}
		catch ( ... ) { return false; }
		std::wstring wsText = _pwWidget->GetTextW();
		TCITEMW tciItem = {};
		tciItem.mask = TCIF_TEXT;
		tciItem.pszText = const_cast<LPWSTR>(wsText.c_str());
		if ( mgGroup.ptTab->InsertItem( mgGroup.ptTab->GetItemCount(), &tciItem, _pwWidget ) == -1 ) {
			mgGroup.vMembers.pop_back();
			return false;
		}
		return true;
	}

	/**
	 * Removes a widget from the group it is in.  A group left with one widget is replaced by that widget.
	 *
	 * \param _wId The ID of the widget.
	 * \return Returns true if the widget was in a group.
	 **/
	bool CMultiSplitter::RemoveFromGroup( WORD _wId ) {
		size_t sMember;
		const size_t sGroup = FindGroupOfMember( _wId, sMember );
		if ( sGroup == SIZE_MAX ) { return false; }
		LSW_MS_GROUP & mgGroup = m_vGroups[sGroup];
		mgGroup.vMembers.erase( mgGroup.vMembers.begin() + sMember );
		if ( m_bDestroying ) { return true; }
		mgGroup.ptTab->DeleteItem( int( sMember ), false );

		if ( mgGroup.vMembers.size() <= 1 ) {
			CTab * ptTab = mgGroup.ptTab;
			CWidget * pwLeft = mgGroup.vMembers.empty() ? nullptr : mgGroup.vMembers[0];
			LSW_MS_RECT * pmrCell = FindCellByWidget( ptTab, m_meRoot );
			m_vGroups.erase( m_vGroups.begin() + sGroup );
			if ( pmrCell ) {
				if ( pwLeft ) {
					pmrCell->u.pqWidget = pwLeft;
				}
				else {
					// Nothing left at all (cannot normally happen): the rectangle is removed with the tab control below.
				}
			}
			if ( pwLeft && pwLeft->Wnd() ) { ::ShowWindow( pwLeft->Wnd(), SW_SHOWNA ); }
			delete ptTab;
		}
		return true;
	}

	/**
	 * Finds the rectangle that holds a widget.
	 *
	 * \param _pwWidget The widget.
	 * \param _mrRoot The root of the tree to search.
	 * \return Returns the rectangle, or nullptr.
	 **/
	CMultiSplitter::LSW_MS_RECT * CMultiSplitter::FindCellByWidget( const CWidget * _pwWidget, LSW_MS_RECT &_mrRoot ) {
		if ( !_pwWidget ) { return nullptr; }
		if ( _mrRoot.bContainsWidget ) { return (_mrRoot.u.pqWidget == _pwWidget) ? &_mrRoot : nullptr; }
		if ( !_mrRoot.u.pmlLayer ) { return nullptr; }
		return FindCellByWidget( _pwWidget, (*_mrRoot.u.pmlLayer) );
	}

	/**
	 * Finds the rectangle that holds a widget in a layer.
	 *
	 * \param _pwWidget The widget.
	 * \param _mlLayer The layer to search.
	 * \return Returns the rectangle, or nullptr.
	 **/
	CMultiSplitter::LSW_MS_RECT * CMultiSplitter::FindCellByWidget( const CWidget * _pwWidget, LSW_MS_LAYER &_mlLayer ) {
		for ( size_t I = 0; I < _mlLayer.vRects.size(); ++I ) {
			LSW_MS_RECT * pmrFound = FindCellByWidget( _pwWidget, _mlLayer.vRects[I] );
			if ( pmrFound ) { return pmrFound; }
		}
		return nullptr;
	}

	/**
	 * Makes sure that only the selected widget of each group is visible, that it is above the group's tab control, and that both
	 *	are redrawn.
	 **/
	void CMultiSplitter::ShowGroupSelections() {
		for ( size_t I = 0; I < m_vGroups.size(); ++I ) {
			const LSW_MS_GROUP & mgGroup = m_vGroups[I];
			if ( !mgGroup.ptTab || !mgGroup.ptTab->Wnd() ) { continue; }
			const int iSel = mgGroup.ptTab->GetCurSel();
			for ( size_t J = 0; J < mgGroup.vMembers.size(); ++J ) {
				CWidget * pwMember = mgGroup.vMembers[J];
				if ( !pwMember || !pwMember->Wnd() ) { continue; }
				if ( int( J ) == iSel ) {
					::SetWindowPos( pwMember->Wnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW );
					::RedrawWindow( pwMember->Wnd(), nullptr, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN );
				}
				else if ( ::GetWindowLongPtrW( pwMember->Wnd(), GWL_STYLE ) & WS_VISIBLE ) {
					::ShowWindow( pwMember->Wnd(), SW_HIDE );
				}
			}
			::RedrawWindow( mgGroup.ptTab->Wnd(), nullptr, NULL, RDW_INVALIDATE | RDW_FRAME );
		}
	}

	/**
	 * Gets the arrangement of the splitter (to be saved).
	 *
	 * \param _lnRoot Receives the arrangement.
	 **/
	void CMultiSplitter::GetLayout( LSW_MS_LAYOUT_NODE &_lnRoot ) const {
		_lnRoot = LSW_MS_LAYOUT_NODE();
		try {
			SaveLayoutNode( m_meRoot, _lnRoot );
		}
		catch ( ... ) { _lnRoot = LSW_MS_LAYOUT_NODE(); }
	}

	/**
	 * Rearranges the splitter to a saved arrangement.  Widgets are found by their IDs in _vWidgets; areas whose widgets are not
	 *	found are left out.  Dockables placed in the arrangement are docked (floating ones are docked), and dockables that were
	 *	docked here but are not in the arrangement are made to float.  Nothing changes if a widget that is not a dockable (such as
	 *	the main view) is docked here but is not in the arrangement.
	 *
	 * \param _lnRoot The arrangement.
	 * \param _vWidgets The widgets that can be placed.
	 * \return Returns true if the splitter was rearranged.
	 **/
	bool CMultiSplitter::SetLayout( const LSW_MS_LAYOUT_NODE &_lnRoot, const std::vector<CWidget *> &_vWidgets ) {
		if ( m_bDragPreview || m_bDestroying ) { return false; }
		try {
			std::vector<CWidget *> vCurrent;
			GatherWidgets( m_meRoot, vCurrent );
			std::vector<CWidget *> vUsable;
			for ( CWidget * pwThis : _vWidgets ) {
				if ( !pwThis || !pwThis->Wnd() ) { continue; }
				const bool bHere = std::find( vCurrent.begin(), vCurrent.end(), pwThis ) != vCurrent.end();
				if ( bHere ) {
					vUsable.push_back( pwThis );
					continue;
				}
				if ( pwThis->IsDockable() ) {
					CDockable * pdThis = static_cast<CDockable *>(pwThis);
					if ( !pdThis->DockedInto() && pwThis->Parent() == this ) { vUsable.push_back( pwThis ); }
				}
			}

			std::vector<WORD> vIds;
			std::vector<const LSW_MS_LAYOUT_NODE *> vStack = { &_lnRoot };
			while ( vStack.size() ) {
				const LSW_MS_LAYOUT_NODE * plnThis = vStack.back();
				vStack.pop_back();
				vIds.insert( vIds.end(), plnThis->vWidgets.begin(), plnThis->vWidgets.end() );
				for ( const auto & lnChild : plnThis->vChildren ) { vStack.push_back( &lnChild ); }
			}
			for ( CWidget * pwThis : vCurrent ) {
				if ( !pwThis->IsDockable() && std::find( vIds.begin(), vIds.end(), WORD( pwThis->Id() ) ) == vIds.end() ) { return false; }
			}

			std::vector<CTab *> vTabs;
			for ( auto & mgGroup : m_vGroups ) {
				if ( mgGroup.ptTab ) { vTabs.push_back( mgGroup.ptTab ); }
			}
			m_vGroups.clear();
			for ( size_t I = m_vLayers.size(); I--; ) {
				LSW_MS_LAYER * pmlTemp = m_vLayers[I];
				m_vLayers[I] = nullptr;
				delete pmlTemp;
			}
			m_vLayers.clear();
			m_meRoot.bContainsWidget = FALSE;
			m_meRoot.u.pmlLayer = nullptr;
			for ( CTab * ptTab : vTabs ) { delete ptTab; }

			std::vector<CWidget *> vPlaced;
			const DWORD dwRootId = m_meRoot.dwId;
			if ( !BuildLayoutNode( _lnRoot, vUsable, vPlaced, m_meRoot ) ) {
				m_meRoot.bContainsWidget = FALSE;
				m_meRoot.u.pmlLayer = nullptr;
			}
			m_meRoot.dwId = dwRootId;

			for ( CWidget * pwThis : vCurrent ) {
				if ( std::find( vPlaced.begin(), vPlaced.end(), pwThis ) != vPlaced.end() ) { continue; }
				if ( pwThis->IsDockable() ) {
					static_cast<CDockable *>(pwThis)->Float();
				}
				else {
					LSW_DT_ATTACH daAttach;
					daAttach.pwWidget = pwThis;
					daAttach.dwId = RootId();
					daAttach.atAttachTo = LSW_AT_RIGHT;
					Attach( daAttach );
				}
			}

			for ( CWidget * pwThis : vPlaced ) {
				size_t sMember;
				if ( pwThis->Wnd() && FindGroupOfMember( WORD( pwThis->Id() ), sMember ) == SIZE_MAX ) { ::ShowWindow( pwThis->Wnd(), SW_SHOWNA ); }
			}
			CalcRects();
			SizeGroups();
			ForceSizeUpdate();
			ShowGroupSelections();
			::RedrawWindow( Wnd(), nullptr, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Saves a rectangle of the layout and everything under it.
	 *
	 * \param _mrRect The rectangle.
	 * \param _lnNode Receives the saved rectangle.
	 **/
	void CMultiSplitter::SaveLayoutNode( const LSW_MS_RECT &_mrRect, LSW_MS_LAYOUT_NODE &_lnNode ) const {
		_lnNode.iDist = _mrRect.iDist;
		_lnNode.bLockToFar = _mrRect.bLockToFar != FALSE;
		if ( _mrRect.bContainsWidget ) {
			_lnNode.bLayer = false;
			if ( !_mrRect.u.pqWidget ) { return; }
			const size_t sGroup = FindGroup( _mrRect.u.pqWidget );
			if ( sGroup != SIZE_MAX ) {
				for ( const CWidget * pwMember : m_vGroups[sGroup].vMembers ) {
					if ( pwMember ) { _lnNode.vWidgets.push_back( WORD( pwMember->Id() ) ); }
				}
				const int iSel = m_vGroups[sGroup].ptTab ? m_vGroups[sGroup].ptTab->GetCurSel() : 0;
				_lnNode.sSelected = size_t( std::max( iSel, 0 ) );
			}
			else {
				_lnNode.vWidgets.push_back( WORD( _mrRect.u.pqWidget->Id() ) );
			}
			return;
		}
		_lnNode.bLayer = true;
		if ( !_mrRect.u.pmlLayer ) { return; }
		_lnNode.stSplitType = _mrRect.u.pmlLayer->stSplitType;
		for ( const auto & mrChild : _mrRect.u.pmlLayer->vRects ) {
			_lnNode.vChildren.push_back( LSW_MS_LAYOUT_NODE() );
			SaveLayoutNode( mrChild, _lnNode.vChildren.back() );
		}
	}

	/**
	 * Builds a rectangle of the layout from a saved one.
	 *
	 * \param _lnNode The saved rectangle.
	 * \param _vWidgets The widgets that can be placed.
	 * \param _vPlaced Receives the widgets placed.
	 * \param _mrRect Receives the rectangle (its ID is not changed).
	 * \return Returns false if nothing in the saved rectangle could be placed.
	 **/
	bool CMultiSplitter::BuildLayoutNode( const LSW_MS_LAYOUT_NODE &_lnNode, const std::vector<CWidget *> &_vWidgets,
		std::vector<CWidget *> &_vPlaced, LSW_MS_RECT &_mrRect ) {
		_mrRect.iDist = std::max( _lnNode.iDist, 0 );
		_mrRect.bLockToFar = _lnNode.bLockToFar ? TRUE : FALSE;
		_mrRect.rRect = LSW_RECT();
		if ( !_lnNode.bLayer ) {
			std::vector<CWidget *> vHere;
			size_t sSelected = 0;
			for ( size_t I = 0; I < _lnNode.vWidgets.size(); ++I ) {
				for ( CWidget * pwThis : _vWidgets ) {
					if ( WORD( pwThis->Id() ) != _lnNode.vWidgets[I] ) { continue; }
					if ( std::find( _vPlaced.begin(), _vPlaced.end(), pwThis ) != _vPlaced.end() ) { break; }
					if ( I == _lnNode.sSelected ) { sSelected = vHere.size(); }
					vHere.push_back( pwThis );
					break;
				}
			}
			if ( vHere.empty() ) { return false; }
			if ( vHere.size() > 1 ) {
				vHere.erase( std::remove_if( vHere.begin() + 1, vHere.end(), []( CWidget * _pwThis ) { return !_pwThis->IsDockable(); } ), vHere.end() );
				if ( !vHere[0]->IsDockable() ) { vHere.resize( 1 ); }
				if ( sSelected >= vHere.size() ) { sSelected = 0; }
			}
			for ( CWidget * pwThis : vHere ) {
				if ( pwThis->IsDockable() ) { static_cast<CDockable *>(pwThis)->SetDockedInto( this, vHere.size() > 1 ); }
			}
			_mrRect.bContainsWidget = TRUE;
			if ( vHere.size() == 1 ) {
				_mrRect.u.pqWidget = vHere[0];
				_vPlaced.push_back( vHere[0] );
				return true;
			}
			const size_t sGroup = CreateGroup();
			if ( sGroup == SIZE_MAX ) {
				_mrRect.u.pqWidget = vHere[0];
				_vPlaced.push_back( vHere[0] );
				return true;
			}
			for ( CWidget * pwThis : vHere ) {
				if ( AddToGroup( sGroup, pwThis ) ) { _vPlaced.push_back( pwThis ); }
			}
			_mrRect.u.pqWidget = m_vGroups[sGroup].ptTab;
			m_vGroups[sGroup].ptTab->SetCurSel( int( sSelected ) );
			return true;
		}

		// A layer.
		LSW_MS_LAYER * pmlLayer = new( std::nothrow ) LSW_MS_LAYER();
		if ( !pmlLayer ) { return false; }
		pmlLayer->stSplitType = _lnNode.stSplitType;
		try {
			m_vLayers.push_back( pmlLayer );
		}
		catch ( ... ) {
			delete pmlLayer;
			return false;
		}
		for ( const auto & lnChild : _lnNode.vChildren ) {
			LSW_MS_RECT mrChild = {};
			mrChild.dwId = ++m_dwIds;
			if ( BuildLayoutNode( lnChild, _vWidgets, _vPlaced, mrChild ) ) {
				pmlLayer->vRects.push_back( mrChild );
			}
		}
		if ( pmlLayer->vRects.empty() ) {
			m_vLayers.erase( std::find( m_vLayers.begin(), m_vLayers.end(), pmlLayer ) );
			delete pmlLayer;
			return false;
		}
		// The last area in a layer takes what is left.
		_mrRect.bContainsWidget = FALSE;
		_mrRect.u.pmlLayer = pmlLayer;
		return true;
	}

	/**
	 * Gathers the widgets in a rectangle of the layout and everything under it (the widgets in groups, not their tab controls).
	 *
	 * \param _mrRect The rectangle.
	 * \param _vWidgets Receives the widgets.
	 **/
	void CMultiSplitter::GatherWidgets( const LSW_MS_RECT &_mrRect, std::vector<CWidget *> &_vWidgets ) const {
		if ( _mrRect.bContainsWidget ) {
			if ( !_mrRect.u.pqWidget ) { return; }
			const size_t sGroup = FindGroup( _mrRect.u.pqWidget );
			if ( sGroup != SIZE_MAX ) {
				for ( CWidget * pwMember : m_vGroups[sGroup].vMembers ) {
					if ( pwMember ) { _vWidgets.push_back( pwMember ); }
				}
			}
			else {
				_vWidgets.push_back( _mrRect.u.pqWidget );
			}
			return;
		}
		if ( !_mrRect.u.pmlLayer ) { return; }
		for ( const auto & mrChild : _mrRect.u.pmlLayer->vRects ) { GatherWidgets( mrChild, _vWidgets ); }
	}

	/**
	 * Moves the tab control of each group to its rectangle (the widgets in a group size themselves from ClientRect()).
	 **/
	void CMultiSplitter::SizeGroups() {
		for ( size_t I = 0; I < m_vGroups.size(); ++I ) {
			LSW_MS_RECT * pmrCell = FindCellByWidget( m_vGroups[I].ptTab, m_meRoot );
			if ( !pmrCell || !m_vGroups[I].ptTab->Wnd() ) { continue; }
			::SetWindowPos( m_vGroups[I].ptTab->Wnd(), HWND_BOTTOM,
				pmrCell->rRect.left, pmrCell->rRect.top, pmrCell->rRect.Width(), pmrCell->rRect.Height(),
				SWP_NOACTIVATE );
		}
	}

}	// namespace lsw
