#include "MXDisasmCallTreePanel.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <algorithm>


namespace mx {

	CDisasmCallTreePanel::CDisasmCallTreePanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsWords[0] = _DEC_WS_8DBE7CCD_Called_by;
			m_swsWords[1] = _DEC_WS_1B62738B_Calls;
			m_swsWords[2] = _DEC_WS_6703857C_Open_something_to_disassemble_to_see_who_calls_whom_;
			m_swsWords[3] = _DEC_WS_F57B11F6_Move_the_caret_into_a_function_to_see_its_callers_and_callees_;
			m_swsWords[4] = _DEC_WS_1A143F63_tail_call;
			m_swsWords[5] = _DEC_WS_A3CF24F1_through_a_pointer;
			m_swsWords[6] = _DEC_WS_B71C2F50_Callers_and_Callees_of_;
		}
		catch ( ... ) {}
	}

	// == Functions.
	/**
	 * Shows the callers and callees of the function that holds the caret.
	 *
	 * \param _ui64Address The address of the caret.
	 * \param _bValid False if there is no caret.
	 **/
	void CDisasmCallTreePanel::ShowCaret( uint64_t _ui64Address, bool _bValid ) {
		if ( !m_pdvhHost || !_bValid || !m_pdvhHost->DisasmDocument().Source() ) {
			if ( m_ui32Root != UINT32_MAX || !m_vItems.empty() ) { SetRoot( UINT32_MAX ); }
			return;
		}
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		if ( m_bNavigating && m_ui64Revision == ddDoc.Revision() ) { return; }
		const CDisasmAnalysis & daAnalysis = ddDoc.Analysis();
		uint32_t ui32Func = ddDoc.IsCodeSpace() ? daAnalysis.FunctionAt( _ui64Address ) : uint32_t( CDisasmAnalysis::MX_AV_NO_FUNCTION );
		if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { ui32Func = UINT32_MAX; }
		if ( m_bNavigating && m_ui32Root != UINT32_MAX && m_ui32Root < daAnalysis.Functions().size() && daAnalysis.Functions()[m_ui32Root].ui64Start == m_ui64Root ) { ui32Func = m_ui32Root; }
		if ( ui32Func == m_ui32Root && m_ui64Revision == ddDoc.Revision() ) { return; }
		SetRoot( ui32Func );
	}

	/**
	 * Makes the rows for a root.
	 *
	 * \param _ui32Root The root node, or UINT32_MAX.
	 **/
	void CDisasmCallTreePanel::SetRoot( uint32_t _ui32Root ) {
		m_vItems.clear();
		m_wsRoot.clear();
		m_ui32Root = _ui32Root;
		m_sTop = 0;
		m_sSel = SIZE_MAX;
		m_sHot = SIZE_MAX;
		try {
			if ( m_pdvhHost && m_pdvhHost->DisasmDocument().Source() ) {
				const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
				m_ui64Revision = ddDoc.Revision();
				const CDisasmCallGraph & dcgCalls = ddDoc.Calls();
				if ( _ui32Root != UINT32_MAX && _ui32Root < dcgCalls.Functions() ) {
					m_ui64Root = dcgCalls.Address( ddDoc.Analysis(), _ui32Root );
					m_wsRoot = ddDoc.FunctionName( _ui32Root );
					for ( int iTree = 0; iTree < 2; ++iTree ) {
						const bool bCallers = iTree == 0;
						MX_ITEM iHead;
						iHead.bHeading = true;
						iHead.bCallers = bCallers;
						iHead.ui32Node = _ui32Root;
						iHead.wsName = m_swsWords[bCallers ? 0 : 1];
						iHead.ui32Count = uint32_t( (bCallers ? dcgCalls.Callers( _ui32Root ) : dcgCalls.Callees( _ui32Root )).size() );
						iHead.bExpandable = iHead.ui32Count != 0;
						m_vItems.push_back( iHead );
						if ( iHead.bExpandable ) { Expand( m_vItems.size() - 1 ); }
					}
					if ( !m_vItems.empty() ) { m_sSel = 0; }
				}
				else { m_ui32Root = UINT32_MAX; }
			}
		}
		catch ( ... ) { m_vItems.clear(); }
		UpdateScroll();
		if ( Wnd() ) { ::InvalidateRect( Wnd(), NULL, FALSE ); }
	}

	/**
	 * Makes a row for a call.
	 *
	 * \param _cCall The call.
	 * \param _ui16Depth The depth.
	 * \param _bCallers True for the callers tree.
	 * \param _bCycle True if the function is an ancestor.
	 * \return Returns the row.
	 **/
	CDisasmCallTreePanel::MX_ITEM CDisasmCallTreePanel::MakeItem( const CDisasmCallGraph::MX_CALL &_cCall, uint16_t _ui16Depth, bool _bCallers, bool _bCycle ) const {
		MX_ITEM iItem;
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const CDisasmCallGraph & dcgCalls = ddDoc.Calls();
		iItem.ui32Node = _cCall.ui32Node;
		iItem.ui32Count = _cCall.ui32Count;
		iItem.ui64Site = _cCall.ui64Site;
		iItem.ui8Kind = _cCall.ui8Kind;
		iItem.ui16Depth = _ui16Depth;
		iItem.bCallers = _bCallers;
		iItem.bCycle = _bCycle;
		iItem.bFunction = dcgCalls.IsFunction( _cCall.ui32Node );
		iItem.ui64Address = dcgCalls.Address( ddDoc.Analysis(), _cCall.ui32Node );
		iItem.wsName = iItem.bFunction ? std::wstring( ddDoc.FunctionName( _cCall.ui32Node ) ) : ddDoc.AddressName( iItem.ui64Address );
		const size_t sChildren = (_bCallers ? dcgCalls.Callers( _cCall.ui32Node ) : dcgCalls.Callees( _cCall.ui32Node )).size();
		iItem.bExpandable = sChildren && !_bCycle && _ui16Depth < MX_CTL_MAX_DEPTH;
		return iItem;
	}

	/**
	 * Shows the children of a row.
	 *
	 * \param _sItem The row.
	 * \return Returns the number of rows added.
	 **/
	size_t CDisasmCallTreePanel::Expand( size_t _sItem ) {
		if ( _sItem >= m_vItems.size() || !m_pdvhHost || m_vItems[_sItem].bExpanded || !m_vItems[_sItem].bExpandable ) { return 0; }
		try {
			const CDisasmCallGraph & dcgCalls = m_pdvhHost->DisasmDocument().Calls();
			const MX_ITEM iParent = m_vItems[_sItem];
			std::vector<uint32_t> vAncestors( 1, m_ui32Root );
			for ( size_t sUp = _sItem; sUp != SIZE_MAX && !m_vItems[sUp].bHeading; sUp = Parent( sUp ) ) { vAncestors.push_back( m_vItems[sUp].ui32Node ); }
			const auto & vCalls = iParent.bCallers ? dcgCalls.Callers( iParent.ui32Node ) : dcgCalls.Callees( iParent.ui32Node );
			std::vector<MX_ITEM> vNew;
			for ( const auto & cCall : vCalls ) {
				if ( m_vItems.size() + vNew.size() >= MX_CTL_MAX_ROWS ) { break; }
				const bool bCycle = std::find( vAncestors.begin(), vAncestors.end(), cCall.ui32Node ) != vAncestors.end();
				vNew.push_back( MakeItem( cCall, uint16_t( iParent.ui16Depth + 1 ), iParent.bCallers, bCycle ) );
			}
			std::stable_sort( vNew.begin(), vNew.end(), []( const MX_ITEM &_iL, const MX_ITEM &_iR ) {
				if ( _iL.bFunction != _iR.bFunction ) { return _iL.bFunction; }
				return _iL.wsName < _iR.wsName;
			} );
			m_vItems[_sItem].bExpanded = true;
			m_vItems.insert( m_vItems.begin() + (_sItem + 1), vNew.begin(), vNew.end() );
			if ( m_sSel != SIZE_MAX && m_sSel > _sItem ) { m_sSel += vNew.size(); }
			return vNew.size();
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Hides the children of a row.
	 *
	 * \param _sItem The row.
	 **/
	void CDisasmCallTreePanel::Collapse( size_t _sItem ) {
		if ( _sItem >= m_vItems.size() || !m_vItems[_sItem].bExpanded ) { return; }
		const uint16_t ui16Depth = m_vItems[_sItem].ui16Depth;
		const bool bHeading = m_vItems[_sItem].bHeading;
		size_t sEnd = _sItem + 1;
		while ( sEnd < m_vItems.size() && !m_vItems[sEnd].bHeading && (bHeading || m_vItems[sEnd].ui16Depth > ui16Depth) ) { ++sEnd; }
		m_vItems.erase( m_vItems.begin() + (_sItem + 1), m_vItems.begin() + sEnd );
		m_vItems[_sItem].bExpanded = false;
		if ( m_sSel != SIZE_MAX && m_sSel > _sItem ) { m_sSel = m_sSel < sEnd ? _sItem : m_sSel - (sEnd - _sItem - 1); }
		m_sHot = SIZE_MAX;
	}

	/**
	 * Expands every row below a row (up to MX_CTL_EXPAND_ALL new rows).
	 *
	 * \param _sItem The row.
	 **/
	void CDisasmCallTreePanel::ExpandAll( size_t _sItem ) {
		if ( _sItem >= m_vItems.size() ) { return; }
		const uint16_t ui16Depth = m_vItems[_sItem].ui16Depth;
		const bool bHeading = m_vItems[_sItem].bHeading;
		size_t sAdded = 0;
		for ( size_t I = _sItem; I < m_vItems.size() && sAdded < MX_CTL_EXPAND_ALL; ++I ) {
			if ( I > _sItem && (m_vItems[I].bHeading || (!bHeading && m_vItems[I].ui16Depth <= ui16Depth)) ) { break; }
			if ( !m_vItems[I].bExpanded && m_vItems[I].bExpandable ) { sAdded += Expand( I ); }
		}
	}

	/**
	 * Gets the parent of a row.
	 *
	 * \param _sItem The row.
	 * \return Returns the parent, or SIZE_MAX.
	 **/
	size_t CDisasmCallTreePanel::Parent( size_t _sItem ) const {
		if ( _sItem >= m_vItems.size() || m_vItems[_sItem].bHeading ) { return SIZE_MAX; }
		const uint16_t ui16Depth = m_vItems[_sItem].ui16Depth;
		for ( size_t I = _sItem; I--; ) {
			if ( m_vItems[I].bHeading || m_vItems[I].ui16Depth < ui16Depth ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Goes to the function of a row, or to the call.
	 *
	 * \param _sItem The row.
	 * \param _bCall True to go to the place that makes the call.
	 **/
	void CDisasmCallTreePanel::GoToItem( size_t _sItem, bool _bCall ) {
		if ( _sItem >= m_vItems.size() || !m_pdvhHost ) { return; }
		const MX_ITEM & iItem = m_vItems[_sItem];
		const uint64_t ui64Address = iItem.bHeading ? m_ui64Root : (_bCall ? iItem.ui64Site : iItem.ui64Address);
		m_bNavigating = true;
		m_pdvhHost->GoTo( ui64Address, true );
		m_bNavigating = false;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height of a row.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmCallTreePanel::RowHeight() {
		return std::max( FontHeight( MX_F_MONO ), FontHeight( MX_F_NORMAL ) ) + Scale( 6 );
	}

	/**
	 * Gets the top of the rows.
	 *
	 * \return Returns the top.
	 **/
	int CDisasmCallTreePanel::ListTop() {
		return Scale( 8 ) + FontHeight( MX_F_BOLD ) + Scale( 8 );
	}

	/**
	 * Gets the number of rows that fit.
	 *
	 * \return Returns the number of rows.
	 **/
	size_t CDisasmCallTreePanel::PageRows() const {
		return size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( RowHeight(), 1 ), 1 ) );
	}

	/**
	 * Gets the row at a point.
	 *
	 * \param _iY The vertical position.
	 * \return Returns the row, or SIZE_MAX.
	 **/
	size_t CDisasmCallTreePanel::RowAt( int _iY ) const {
		if ( _iY < ListTop() ) { return SIZE_MAX; }
		const size_t sIdx = m_sTop + size_t( (_iY - ListTop()) / std::max( RowHeight(), 1 ) );
		return sIdx < m_vItems.size() ? sIdx : SIZE_MAX;
	}

	/**
	 * Gets the left of the expander of a row.
	 *
	 * \param _sItem The row.
	 * \return Returns the position.
	 **/
	int CDisasmCallTreePanel::ExpanderX( size_t _sItem ) const {
		const int iDepth = _sItem < m_vItems.size() ? int( std::min<uint16_t>( m_vItems[_sItem].ui16Depth, 24 ) ) : 0;
		return Scale( 8 ) + iDepth * Scale( 16 );
	}

	/**
	 * Selects a row and scrolls to it.
	 *
	 * \param _sItem The row.
	 **/
	void CDisasmCallTreePanel::Select( size_t _sItem ) {
		if ( m_vItems.empty() ) { return; }
		m_sSel = std::min( _sItem, m_vItems.size() - 1 );
		const size_t sPage = PageRows();
		if ( m_sSel < m_sTop ) { m_sTop = m_sSel; }
		else if ( m_sSel >= m_sTop + sPage ) { m_sTop = m_sSel - sPage + 1; }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Updates the scroll bar.
	 **/
	void CDisasmCallTreePanel::UpdateScroll() {
		if ( !Wnd() ) { return; }
		const size_t sPage = PageRows();
		const size_t sMax = m_vItems.size() > sPage ? m_vItems.size() - sPage : 0;
		m_sTop = std::min( m_sTop, sMax );
		SCROLLINFO siInfo = { sizeof( siInfo ) };
		siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		siInfo.nMin = 0;
		siInfo.nMax = int( m_vItems.size() ? m_vItems.size() - 1 : 0 );
		siInfo.nPage = UINT( sPage );
		siInfo.nPos = int( m_sTop );
		::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
	}

	/**
	 * Draws the pane.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmCallTreePanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iW = int( _rClient.Width() );
		::SetBkMode( _hDc, TRANSPARENT );
		LSW_RECT rHead = _rClient;
		rHead.left = Scale( 12 );
		rHead.right = iW - Scale( 12 );
		rHead.top = Scale( 8 );
		rHead.bottom = rHead.top + FontHeight( MX_F_BOLD );
		if ( m_vItems.empty() ) {
			const bool bSource = m_pdvhHost && m_pdvhHost->DisasmDocument().Source();
			Text( _hDc, m_swsWords[bSource ? 3 : 2].c_str(), rHead, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			return;
		}
		std::wstring wsHead = m_swsWords[6];
		wsHead += m_wsRoot;
		Text( _hDc, wsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		const int iRh = RowHeight();
		const int iAddrW = Scale( 130 );
		for ( size_t I = m_sTop; I < m_vItems.size(); ++I ) {
			const int iY = ListTop() + int( I - m_sTop ) * iRh;
			if ( iY >= int( _rClient.bottom ) ) { break; }
			const MX_ITEM & iItem = m_vItems[I];
			LSW_RECT rRow;
			rRow.left = Scale( 4 );
			rRow.right = iW - Scale( 4 );
			rRow.top = iY;
			rRow.bottom = iY + iRh;
			if ( I == m_sSel ) { FillRoundRect( _hDc, rRow, Scale( 4 ), m_bFocused ? cColors.crSelected : Blend( cColors.crBack, cColors.crSelected, 0.55 ), cColors.crSelected, false ); }
			else if ( I == m_sHot ) { FillRoundRect( _hDc, rRow, Scale( 4 ), cColors.crHover, cColors.crHover, false ); }
			int iX = ExpanderX( I );
			LSW_RECT rCell = rRow;
			rCell.left = iX;
			rCell.right = iX + Scale( 14 );
			if ( iItem.bExpandable ) {
				const wchar_t wcArrow[2] = { iItem.bExpanded ? wchar_t( 0x25BE ) : wchar_t( 0x25B8 ), 0 };
				Text( _hDc, wcArrow, rCell, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
			else if ( iItem.bCycle ) {
				const wchar_t wcCycle[2] = { wchar_t( 0x21BB ), 0 };
				Text( _hDc, wcCycle, rCell, MX_F_NORMAL, cColors.crWarning, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
			iX += Scale( 16 );
			rCell.left = iX;
			rCell.right = iItem.bHeading ? rRow.right - Scale( 8 ) : std::max( iX + Scale( 40 ), int( rRow.right ) - iAddrW - Scale( 8 ) );
			if ( iItem.bHeading ) {
				std::wstring wsText = iItem.wsName;
				wsText.append( 2, L' ' );
				wsText.push_back( L'(' );
				wsText += std::to_wstring( iItem.ui32Count );
				wsText.push_back( L')' );
				Text( _hDc, wsText.c_str(), rCell, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
				continue;
			}
			std::wstring wsMore;
			if ( iItem.ui32Count > 1 ) {
				wsMore.push_back( wchar_t( 0x00D7 ) );
				wsMore += std::to_wstring( iItem.ui32Count );
			}
			if ( iItem.ui8Kind == CDisasmCallGraph::MX_CK_TAIL || iItem.ui8Kind == CDisasmCallGraph::MX_CK_POINTER ) {
				if ( !wsMore.empty() ) {
					wsMore.push_back( L' ' );
					wsMore.push_back( wchar_t( 0x00B7 ) );
					wsMore.push_back( L' ' );
				}
				wsMore += m_swsWords[iItem.ui8Kind == CDisasmCallGraph::MX_CK_TAIL ? 4 : 5];
			}
			const int iMoreW = wsMore.empty() ? 0 : TextWidth( _hDc, wsMore.c_str(), MX_F_SMALL ) + Scale( 10 );
			LSW_RECT rName = rCell;
			rName.right = std::max( int( rName.left ) + Scale( 30 ), int( rCell.right ) - iMoreW );
			const int iNameW = std::min( TextWidth( _hDc, iItem.wsName.c_str(), MX_F_MONO ), int( rName.Width() ) );
			Text( _hDc, iItem.wsName.c_str(), rName, MX_F_MONO, iItem.bFunction ? (iItem.bCycle ? cColors.crSubtle : LabelColor()) : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			if ( !wsMore.empty() ) {
				LSW_RECT rMore = rCell;
				rMore.left = rName.left + iNameW + Scale( 10 );
				Text( _hDc, wsMore.c_str(), rMore, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			}
			LSW_RECT rAddr = rRow;
			rAddr.left = rRow.right - iAddrW;
			rAddr.right = rRow.right - Scale( 8 );
			if ( m_pdvhHost ) {
				const std::wstring wsAddr = m_pdvhHost->DisasmDocument().AddressText( iItem.ui64Address, false );
				Text( _hDc, wsAddr.c_str(), rAddr, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
		}
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_VSCROLL.
	 *
	 * \param _uScrollPos The position.
	 * \param _uScrollType The request.
	 * \param _pwWidget The scroll bar control, or nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const size_t sPage = PageRows();
		switch ( _uScrollType ) {
			case SB_LINEUP : { m_sTop = m_sTop ? m_sTop - 1 : 0; break; }
			case SB_LINEDOWN : { ++m_sTop; break; }
			case SB_PAGEUP : { m_sTop = m_sTop > sPage ? m_sTop - sPage : 0; break; }
			case SB_PAGEDOWN : { m_sTop += sPage; break; }
			case SB_TOP : { m_sTop = 0; break; }
			case SB_BOTTOM : { m_sTop = m_vItems.size(); break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { m_sTop = size_t( std::max( siInfo.nTrackPos, 0 ) ); }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEWHEEL.
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::MouseWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		const int iMove = ::MulDiv( -GET_WHEEL_DELTA_WPARAM( _dwVirtKeys ), 3, WHEEL_DELTA );
		if ( iMove < 0 ) { m_sTop = m_sTop > size_t( -iMove ) ? m_sTop - size_t( -iMove ) : 0; }
		else { m_sTop += size_t( iMove ); }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const size_t sItem = RowAt( _pCursorPos.y );
		if ( sItem == SIZE_MAX ) { return LSW_H_HANDLED; }
		const int iX = ExpanderX( sItem );
		if ( _pCursorPos.x >= iX - Scale( 2 ) && _pCursorPos.x < iX + Scale( 16 ) && m_vItems[sItem].bExpandable ) {
			if ( m_vItems[sItem].bExpanded ) { Collapse( sItem ); }
			else { Expand( sItem ); }
		}
		Select( sItem );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDBLCLK.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		const size_t sItem = RowAt( _pCursorPos.y );
		if ( sItem == SIZE_MAX ) { return LSW_H_HANDLED; }
		if ( m_vItems[sItem].bHeading ) {
			if ( m_vItems[sItem].bExpanded ) { Collapse( sItem ); }
			else { Expand( sItem ); }
			Select( sItem );
			return LSW_H_HANDLED;
		}
		GoToItem( sItem, false );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sItem = RowAt( _pCursorPos.y );
		if ( sItem != m_sHot ) {
			m_sHot = sItem;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHot != SIZE_MAX ) {
			m_sHot = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_KEYDOWN.
	 *
	 * \param _uiKeyCode The key.
	 * \param _uiFlags The flags.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( m_vItems.empty() ) { return LSW_H_CONTINUE; }
		const size_t sSel = m_sSel == SIZE_MAX ? 0 : std::min( m_sSel, m_vItems.size() - 1 );
		const size_t sPage = PageRows();
		switch ( _uiKeyCode ) {
			case VK_UP : { Select( sSel ? sSel - 1 : 0 ); break; }
			case VK_DOWN : { Select( sSel + 1 ); break; }
			case VK_PRIOR : { Select( sSel > sPage ? sSel - sPage : 0 ); break; }
			case VK_NEXT : { Select( sSel + sPage ); break; }
			case VK_HOME : { Select( 0 ); break; }
			case VK_END : { Select( m_vItems.size() - 1 ); break; }
			case VK_RIGHT : {
				if ( m_vItems[sSel].bExpandable && !m_vItems[sSel].bExpanded ) { Expand( sSel ); }
				else if ( m_vItems[sSel].bExpanded && sSel + 1 < m_vItems.size() ) { Select( sSel + 1 ); return LSW_H_HANDLED; }
				Select( sSel );
				break;
			}
			case VK_LEFT : {
				if ( m_vItems[sSel].bExpanded ) {
					Collapse( sSel );
					Select( sSel );
				}
				else {
					const size_t sParent = Parent( sSel );
					if ( sParent != SIZE_MAX ) { Select( sParent ); }
				}
				break;
			}
			case VK_RETURN : {
				if ( ::GetKeyState( VK_CONTROL ) < 0 && !m_vItems[sSel].bHeading && m_vItems[sSel].bFunction ) { SetRoot( m_vItems[sSel].ui32Node ); }
				else { GoToItem( sSel, ::GetKeyState( VK_SHIFT ) < 0 ); }
				break;
			}
			case VK_ESCAPE : {
				if ( m_pdvhHost ) { m_pdvhHost->FocusListing(); }
				break;
			}
			default : { return LSW_H_CONTINUE; }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CONTEXTMENU.
	 *
	 * \param _pwControl The control.
	 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
	 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmCallTreePanel::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		size_t sItem = m_sSel;
		if ( _iX == -1 && _iY == -1 ) {
			POINT pPt = { Scale( 40 ), ListTop() + int( (sItem != SIZE_MAX && sItem >= m_sTop ? sItem - m_sTop : 0) + 1 ) * RowHeight() };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		else {
			POINT pPt = { _iX, _iY };
			::ScreenToClient( Wnd(), &pPt );
			const size_t sHit = RowAt( pPt.y );
			if ( sHit != SIZE_MAX ) {
				sItem = sHit;
				Select( sHit );
			}
		}
		if ( sItem >= m_vItems.size() ) { return LSW_H_HANDLED; }
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return LSW_H_HANDLED; }
		try {
			const MX_ITEM & iItem = m_vItems[sItem];
			const wchar_t wcEnter[] = { L'E', L'n', L't', L'e', L'r', 0 };
			const wchar_t wcShiftEnter[] = { L'S', L'h', L'i', L'f', L't', L'+', L'E', L'n', L't', L'e', L'r', 0 };
			const wchar_t wcCtrlEnter[] = { L'C', L't', L'r', L'l', L'+', L'E', L'n', L't', L'e', L'r', 0 };
			auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, const wchar_t * _pwcKey, bool _bEnabled ) {
				std::wstring wsText = _swsText;
				if ( _pwcKey ) {
					wsText.push_back( L'\t' );
					wsText += _pwcKey;
				}
				::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? MF_ENABLED : MF_GRAYED), _uiId, wsText.c_str() );
			};
			fItem( MX_CTC_GO, _DEC_WS_D2363704__Go_to_Function, wcEnter, !iItem.bHeading );
			fItem( MX_CTC_GO_CALL, _DEC_WS_37391614_Go_to_the__Call, wcShiftEnter, !iItem.bHeading );
			fItem( MX_CTC_ROOT, _DEC_WS_DF4C450F_Show_as__Root, wcCtrlEnter, !iItem.bHeading && iItem.bFunction );
			::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
			fItem( MX_CTC_EXPAND_ALL, _DEC_WS_CCA68CD6__Expand_All_Below, nullptr, iItem.bExpandable || iItem.bExpanded );
			fItem( MX_CTC_COLLAPSE_ALL, _DEC_WS_3AF48702_C_ollapse_All, nullptr, true );
			const UINT uiCmd = UINT( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, _iX, _iY, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			hMenu = NULL;
			switch ( uiCmd ) {
				case MX_CTC_GO : { GoToItem( sItem, false ); break; }
				case MX_CTC_GO_CALL : { GoToItem( sItem, true ); break; }
				case MX_CTC_ROOT : { SetRoot( m_vItems[sItem].ui32Node ); break; }
				case MX_CTC_EXPAND_ALL : {
					ExpandAll( sItem );
					Select( sItem );
					break;
				}
				case MX_CTC_COLLAPSE_ALL : {
					for ( size_t I = m_vItems.size(); I--; ) {
						if ( m_vItems[I].bHeading && m_vItems[I].bExpanded ) { Collapse( I ); }
					}
					m_sTop = 0;
					Select( 0 );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {
			if ( hMenu ) { ::DestroyMenu( hMenu ); }
		}
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

}	// namespace mx
