#include "MXDisasmListingView.h"
#include "../Layouts/MXDisassemblerLayout.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>
#include <Helpers/LSWHelpers.h>

#include <algorithm>


namespace mx {

	CDisasmListingView::CDisasmListingView( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsHeader[0] = _DEC_WS_96E13B49_Disassembly;
			m_swsHeader[1] = _DEC_WS_C2F3561D_Address;
			m_swsHeader[2] = _DEC_WS_70586CCA_Bytes;
			m_swsHeader[3] = _DEC_WS_FD266E81_Instruction;
			m_swsHeader[4] = _DEC_WS_5BC96BF0_Comment;
			m_swsHeader[5] = _DEC_WS_8069546E_Stack;
			m_swsEmpty[0] = _DEC_WS_0AF16CF0_Nothing_to_disassemble_yet;
			m_swsEmpty[1] = _DEC_WS_61A21684_Open_an_executable__a_NES_ROM__or_any_other_file__Ctrl_O___or_disassemble_the_process_MHS_X_is_attached_to__Ctrl_Shift_P__;
		}
		catch ( ... ) {}
	}

	// == Functions.
	/**
	 * Updates the view after the document changed.
	 **/
	void CDisasmListingView::Refresh() {
		if ( !m_pdvhHost ) { return; }
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		if ( ddDoc.Revision() != m_ui64Revision ) {
			m_ui64Revision = ddDoc.Revision();
			const auto & vLines = ddDoc.Lines();
			if ( vLines.empty() ) {
				m_bHaveCaret = false;
				m_sCaret = m_sAnchor = m_sTop = 0;
				m_sHot = SIZE_MAX;
			}
			else {
				size_t sLine = m_bHaveCaret ? ddDoc.LineOf( m_ui64Caret ) : SIZE_MAX;
				if ( sLine == SIZE_MAX ) {
					sLine = 0;
					while ( sLine + 1 < vLines.size() && !vLines[sLine].ui64Size ) { ++sLine; }
				}
				const bool bWasCaretVisible = m_sCaret >= m_sTop && m_sCaret < m_sTop + PageLines();
				const size_t sOffset = bWasCaretVisible ? m_sCaret - m_sTop : 0;
				m_sCaret = m_sAnchor = sLine;
				m_ui64Caret = vLines[sLine].ui64Address;
				m_bHaveCaret = true;
				m_sTop = (bWasCaretVisible && sLine >= sOffset) ? sLine - sOffset : m_sTop;
				m_sTop = std::min( m_sTop, vLines.size() - 1 );
				m_sHot = SIZE_MAX;
			}
		}
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Moves the caret to an address.
	 *
	 * \param _ui64Address The address.
	 * \param _bCenter If true, the line is centered; otherwise the view scrolls only if needed.
	 * \return Returns true if the address is in the listing.
	 **/
	bool CDisasmListingView::SetCaretAddress( uint64_t _ui64Address, bool _bCenter ) {
		if ( !m_pdvhHost ) { return false; }
		Refresh();
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const size_t sLine = ddDoc.LineOf( _ui64Address );
		if ( sLine == SIZE_MAX ) { return false; }
		const size_t sFirst = ddDoc.FirstLineOf( _ui64Address );
		m_sCaret = m_sAnchor = sLine;
		m_ui64Caret = ddDoc.Lines()[sLine].ui64Address;
		m_bHaveCaret = true;
		const size_t sPage = PageLines();
		if ( _bCenter ) {
			ScrollTo( sFirst > sPage / 3 ? sFirst - sPage / 3 : 0 );
		}
		else if ( sFirst < m_sTop || sLine >= m_sTop + sPage ) {
			ScrollTo( sFirst > 2 ? sFirst - 2 : 0 );
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Moves the caret to a line (without telling the host).
	 *
	 * \param _sLine The line.
	 * \return Returns true if the line exists.
	 **/
	bool CDisasmListingView::SetCaretLine( size_t _sLine ) {
		if ( !m_pdvhHost || _sLine >= TotalLines() ) { return false; }
		MoveCaret( _sLine, false, false );
		return true;
	}

	/**
	 * Gets the address the line with the caret refers to.
	 *
	 * \param _ui64Target Receives the address.
	 * \return Returns true if the line refers to an address.
	 **/
	bool CDisasmListingView::CaretTarget( uint64_t &_ui64Target ) const {
		if ( !m_pdvhHost || !m_bHaveCaret ) { return false; }
		CDisasmDocument::MX_LINE_TEXT ltText;
		if ( !m_pdvhHost->DisasmDocument().LineText( m_sCaret, ltText ) || !ltText.bTarget ) { return false; }
		_ui64Target = ltText.ui64Target;
		return true;
	}

	/**
	 * Sets what is shown.
	 *
	 * \param _bBytes True to show the bytes column.
	 * \param _bArrows True to show branch arrows.
	 * \param _bStack True to show the height of the stack.
	 **/
	void CDisasmListingView::SetOptions( bool _bBytes, bool _bArrows, bool _bStack ) {
		m_bBytes = _bBytes;
		m_bArrows = _bArrows;
		m_bStack = _bStack;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the selected lines as text.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CDisasmListingView::SelectedText() const {
		if ( !m_bHaveCaret ) { return CSecureWString(); }
		return LinesText( std::min( m_sCaret, m_sAnchor ), std::max( m_sCaret, m_sAnchor ) );
	}

	/**
	 * Gets lines as text.
	 *
	 * \param _sFirst The first line.
	 * \param _sLast The last line (inclusive).
	 * \return Returns the text.
	 **/
	CSecureWString CDisasmListingView::LinesText( size_t _sFirst, size_t _sLast ) const {
		CSecureWString swsRet;
		if ( !m_pdvhHost || _sFirst > _sLast ) { return swsRet; }
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const size_t sFirst = _sFirst, sLast = std::min( _sLast, sFirst + 100000 );
			for ( size_t I = sFirst; I <= sLast && I < ddDoc.Lines().size(); ++I ) {
				CDisasmDocument::MX_LINE_TEXT ltText;
				if ( !ddDoc.LineText( I, ltText ) ) { continue; }
				const uint8_t ui8Kind = ddDoc.Lines()[I].ui8Kind;
				if ( ui8Kind == CDisasmDocument::MX_LK_SEPARATOR ) { continue; }
				std::wstring wsLine;
				if ( ui8Kind == CDisasmDocument::MX_LK_LABEL ) {
					wsLine = ltText.wsMnemonic;
				}
				else {
					wsLine = ltText.wsAddress;
					wsLine.append( 2, L' ' );
					if ( m_bBytes ) {
						std::wstring wsBytes = ltText.wsBytes;
						if ( wsBytes.size() < 10 ) { wsBytes.append( 10 - wsBytes.size(), L' ' ); }
						wsLine += wsBytes;
						wsLine.append( 2, L' ' );
					}
					std::wstring wsMn = ltText.wsMnemonic;
					if ( wsMn.size() < 6 ) { wsMn.append( 6 - wsMn.size(), L' ' ); }
					wsLine += wsMn;
					wsLine.push_back( L' ' );
					wsLine += ltText.wsOperands;
				}
				if ( !ltText.wsComment.empty() ) {
					while ( wsLine.size() < 48 ) { wsLine.push_back( L' ' ); }
					wsLine.push_back( L';' );
					wsLine.push_back( L' ' );
					wsLine += ltText.wsComment;
				}
				while ( !wsLine.empty() && wsLine.back() == L' ' ) { wsLine.pop_back(); }
				swsRet += wsLine;
				swsRet.push_back( L'\r' );
				swsRet.push_back( L'\n' );
			}
		}
		catch ( ... ) { swsRet.clear(); }
		return swsRet;
	}

	/**
	 * Gets the name of the function that holds the caret.
	 *
	 * \return Returns the name, or an empty string.
	 **/
	CSecureWString CDisasmListingView::CaretFunction() const {
		if ( !m_pdvhHost || !m_bHaveCaret ) { return CSecureWString(); }
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const uint32_t ui32Func = ddDoc.Analysis().FunctionAt( m_ui64Caret );
		if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { return CSecureWString(); }
		return ddDoc.FunctionName( ui32Func );
	}

	/**
	 * Gets the addresses of the first and last visible lines.
	 *
	 * \param _ui64First Receives the address of the first visible line.
	 * \param _ui64Last Receives the address of the last byte of the last visible line.
	 * \return Returns true if any line is visible.
	 **/
	bool CDisasmListingView::VisibleRange( uint64_t &_ui64First, uint64_t &_ui64Last ) const {
		if ( !m_pdvhHost ) { return false; }
		const auto & vLines = m_pdvhHost->DisasmDocument().Lines();
		if ( m_sTop >= vLines.size() ) { return false; }
		const size_t sLast = std::min( vLines.size(), m_sTop + PageLines() ) - 1;
		_ui64First = vLines[m_sTop].ui64Address;
		_ui64Last = vLines[sLast].ui64Address + (vLines[sLast].ui64Size ? vLines[sLast].ui64Size - 1 : 0);
		if ( _ui64Last < _ui64First ) { _ui64Last = _ui64First; }
		return true;
	}

	/**
	 * Moves the caret to the next or previous line that uses the highlighted word, wrapping around at the end.
	 *
	 * \param _bNext True for the next line, false for the previous line.
	 * \return Returns true if a line was found.
	 **/
	bool CDisasmListingView::FindHighlight( bool _bNext ) {
		if ( !m_pdvhHost || m_pdvhHost->HighlightWord().empty() || !m_bHaveCaret ) { return false; }
		const size_t sTotal = TotalLines();
		if ( !sTotal ) { return false; }
		const size_t sLimit = std::min<size_t>( sTotal, 2000000 );
		size_t sLine = m_sCaret;
		for ( size_t I = 0; I < sLimit; ++I ) {
			if ( _bNext ) { sLine = (sLine + 1 < sTotal) ? sLine + 1 : 0; }
			else { sLine = sLine ? sLine - 1 : sTotal - 1; }
			if ( sLine == m_sCaret ) { break; }
			if ( LineUsesHighlight( sLine ) ) {
				MoveCaret( sLine, false, false );
				EnsureVisible( sLine, false );
				m_pdvhHost->CaretMoved( m_ui64Caret );
				return true;
			}
		}
		return false;
	}

	/**
	 * Determines whether a line uses the highlighted word.
	 *
	 * \param _sLine The line.
	 * \return Returns true if the line uses the highlighted word.
	 **/
	bool CDisasmListingView::LineUsesHighlight( size_t _sLine ) const {
		if ( !m_pdvhHost ) { return false; }
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		if ( _sLine >= ddDoc.Lines().size() ) { return false; }
		try {
			CDisasmDocument::MX_LINE_TEXT ltText;
			if ( !ddDoc.LineText( _sLine, ltText, false ) ) { return false; }
			const uint8_t ui8Kind = ddDoc.Lines()[_sLine].ui8Kind;
			if ( ui8Kind == CDisasmDocument::MX_LK_SEPARATOR || ui8Kind == CDisasmDocument::MX_LK_GAP ) { return false; }
			if ( ui8Kind == CDisasmDocument::MX_LK_LABEL ) {
				std::wstring wsName = ltText.wsMnemonic;
				if ( !wsName.empty() && wsName.back() == L':' ) { wsName.pop_back(); }
				return m_pdvhHost->HighlightMatches( wsName, MX_DTK_SYMBOL );
			}
			if ( ui8Kind == CDisasmDocument::MX_LK_CODE && m_pdvhHost->HighlightMatches( ltText.wsMnemonic, MX_DTK_MNEMONIC ) ) { return true; }
			for ( const auto & dtTok : ltText.vTokens ) {
				if ( dtTok.ui32Start >= ltText.wsOperands.size() ) { break; }
				if ( m_pdvhHost->HighlightMatches( ltText.wsOperands.substr( dtTok.ui32Start, dtTok.ui32Length ), dtTok.ui8Kind ) ) { return true; }
			}
		}
		catch ( ... ) {}
		return false;
	}

	/**
	 * Gets the height of a line.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmListingView::LineHeight() {
		return FontHeight( MX_F_MONO ) + Scale( 5 );
	}

	/**
	 * Gets the height of the header.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmListingView::HeaderHeight() {
		return Scale( 34 ) + FontHeight( MX_F_SMALL ) + Scale( 10 );
	}

	/**
	 * Gets the number of lines that fit.
	 *
	 * \return Returns the number of whole lines that fit.
	 **/
	size_t CDisasmListingView::PageLines() const {
		const int iH = int( ClientRect().Height() ) - HeaderHeight();
		return size_t( std::max( iH / std::max( LineHeight(), 1 ), 1 ) );
	}

	/**
	 * Gets the number of lines of the document.
	 *
	 * \return Returns the number of lines.
	 **/
	size_t CDisasmListingView::TotalLines() const {
		return m_pdvhHost ? m_pdvhHost->DisasmDocument().Lines().size() : 0;
	}

	/**
	 * Gets the line at a vertical position.
	 *
	 * \param _iY The vertical position.
	 * \return Returns the index of the line, or SIZE_MAX.
	 **/
	size_t CDisasmListingView::LineAt( int _iY ) const {
		if ( _iY < HeaderHeight() ) { return SIZE_MAX; }
		const size_t sLine = m_sTop + size_t( (_iY - HeaderHeight()) / std::max( LineHeight(), 1 ) );
		return sLine < TotalLines() ? sLine : SIZE_MAX;
	}

	/**
	 * Computes the columns.
	 *
	 * \return Returns the columns.
	 **/
	CDisasmListingView::MX_COLUMNS CDisasmListingView::Columns() {
		if ( !m_iCharW ) {
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				LSW_SELECTOBJECT soFont( hDc, Font( MX_F_MONO ) );
				SIZE sSize = {};
				const wchar_t wcZero = L'0';
				if ( ::GetTextExtentPoint32W( hDc, &wcZero, 1, &sSize ) ) { m_iCharW = sSize.cx; }
				::ReleaseDC( Wnd(), hDc );
			}
			if ( m_iCharW <= 0 ) { m_iCharW = Scale( 8 ); }
		}
		const int iCw = m_iCharW;
		const int iDigits = m_pdvhHost ? int( m_pdvhHost->DisasmDocument().AddressDigits() ) : 4;
		const CDisasmArch * pdaArch = m_pdvhHost ? m_pdvhHost->DisasmDocument().Arch() : nullptr;
		const CDisasmArch::MX_COLUMNS cWidths = pdaArch ? pdaArch->ListingColumns() : CDisasmArch::MX_COLUMNS();
		MX_COLUMNS cCols;
		cCols.iGutter = m_bArrows ? Scale( 56 ) : Scale( 12 );
		cCols.iAddress = cCols.iGutter + Scale( 6 );
		cCols.iStack = cCols.iAddress + (iDigits + 3) * iCw;
		const bool bStack = m_bStack && pdaArch && pdaArch->Lifter() && m_pdvhHost && m_pdvhHost->DisasmDocument().IsCodeSpace();
		cCols.iBytes = cCols.iStack + (bStack ? 8 * iCw : 0);
		cCols.iMnemonic = m_bBytes ? cCols.iBytes + int( cWidths.ui32Bytes ) * iCw : cCols.iBytes;
		cCols.iOperands = cCols.iMnemonic + int( cWidths.ui32Mnemonic ) * iCw;
		cCols.iComment = cCols.iOperands + int( cWidths.ui32Operands ) * iCw;
		return cCols;
	}

	/**
	 * Moves the caret to a line.
	 *
	 * \param _sLine The line.
	 * \param _bExtend If true, the selection is extended.
	 * \param _bNotify If true, the host is told.
	 **/
	void CDisasmListingView::MoveCaret( size_t _sLine, bool _bExtend, bool _bNotify ) {
		const size_t sTotal = TotalLines();
		if ( !sTotal || !m_pdvhHost ) { return; }
		_sLine = std::min( _sLine, sTotal - 1 );
		m_sCaret = _sLine;
		if ( !_bExtend ) { m_sAnchor = _sLine; }
		m_ui64Caret = m_pdvhHost->DisasmDocument().Lines()[_sLine].ui64Address;
		m_bHaveCaret = true;
		EnsureVisible( _sLine, false );
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( _bNotify ) { m_pdvhHost->CaretMoved( m_ui64Caret ); }
	}

	/**
	 * Scrolls so that a line is visible.
	 *
	 * \param _sLine The line.
	 * \param _bCenter If true, the line is centered.
	 **/
	void CDisasmListingView::EnsureVisible( size_t _sLine, bool _bCenter ) {
		const size_t sPage = PageLines();
		if ( _bCenter ) {
			ScrollTo( _sLine > sPage / 2 ? _sLine - sPage / 2 : 0 );
			return;
		}
		if ( _sLine < m_sTop ) { ScrollTo( _sLine ); }
		else if ( _sLine >= m_sTop + sPage ) { ScrollTo( _sLine - sPage + 1 ); }
	}

	/**
	 * Scrolls.
	 *
	 * \param _sTop The new first visible line.
	 **/
	void CDisasmListingView::ScrollTo( size_t _sTop ) {
		const size_t sTotal = TotalLines(), sPage = PageLines();
		const size_t sMax = sTotal > sPage ? sTotal - sPage : 0;
		_sTop = std::min( _sTop, sMax );
		if ( _sTop == m_sTop ) {
			UpdateScroll();
			return;
		}
		m_sTop = _sTop;
		m_sHot = SIZE_MAX;
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( m_pdvhHost ) { m_pdvhHost->ListingScrolled(); }
	}

	/**
	 * Updates the scroll bar.
	 **/
	void CDisasmListingView::UpdateScroll() {
		const size_t sTotal = TotalLines();
		SCROLLINFO siInfo = { sizeof( siInfo ) };
		siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
		siInfo.nMin = 0;
		siInfo.nMax = int( std::min<size_t>( sTotal ? sTotal - 1 : 0, 0x7FFFFFF0 ) );
		siInfo.nPage = UINT( std::min<size_t>( PageLines(), 0x7FFFFFF0 ) );
		siInfo.nPos = int( std::min<size_t>( m_sTop, 0x7FFFFFF0 ) );
		::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
	}

	/**
	 * Finds the arrows of the visible lines.
	 *
	 * \param _sLast One past the last visible line.
	 **/
	void CDisasmListingView::BuildArrows( size_t _sLast ) {
		m_vArrows.clear();
		if ( !m_pdvhHost ) { return; }
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const CDisasmAnalysis & daAnalysis = ddDoc.Analysis();
			const auto & vLines = ddDoc.Lines();
			std::vector<CDisasmAnalysis::MX_XREF> vFrom;
			auto fAdd = [&]( size_t _sFrom, size_t _sTo, bool _bCond ) {
				if ( _sFrom == SIZE_MAX || _sTo == SIZE_MAX || _sFrom == _sTo ) { return; }
				for ( const auto & aArrow : m_vArrows ) {
					if ( aArrow.sFrom == _sFrom && aArrow.sTo == _sTo ) { return; }
				}
				MX_ARROW aArrow;
				aArrow.sFrom = _sFrom;
				aArrow.sTo = _sTo;
				aArrow.bConditional = _bCond;
				m_vArrows.push_back( aArrow );
			};
			for ( size_t I = m_sTop; I < _sLast && I < vLines.size() && m_vArrows.size() < 96; ++I ) {
				const CDisasmDocument::MX_LINE & lLine = vLines[I];
				if ( lLine.ui8Kind == CDisasmDocument::MX_LK_CODE ) {
					daAnalysis.XrefsFrom( lLine.ui64Address, vFrom );
					for ( const auto & xRef : vFrom ) {
						if ( xRef.ui8Kind == CDisasmAnalysis::MX_XK_BRANCH || xRef.ui8Kind == CDisasmAnalysis::MX_XK_JUMP ) {
							fAdd( I, ddDoc.LineOf( xRef.ui64To ), xRef.ui8Kind == CDisasmAnalysis::MX_XK_BRANCH );
						}
					}
				}
				else if ( lLine.ui8Kind == CDisasmDocument::MX_LK_LABEL ) {
					const auto pRange = daAnalysis.XrefsTo( lLine.ui64Address );
					for ( size_t J = pRange.first; J < pRange.second && m_vArrows.size() < 96; ++J ) {
						const CDisasmAnalysis::MX_XREF & xRef = daAnalysis.Xrefs()[J];
						if ( xRef.ui8Kind != CDisasmAnalysis::MX_XK_BRANCH && xRef.ui8Kind != CDisasmAnalysis::MX_XK_JUMP ) { continue; }
						fAdd( ddDoc.LineOf( xRef.ui64From ), ddDoc.LineOf( lLine.ui64Address ), xRef.ui8Kind == CDisasmAnalysis::MX_XK_BRANCH );
					}
				}
			}
			std::stable_sort( m_vArrows.begin(), m_vArrows.end(), []( const MX_ARROW &_aL, const MX_ARROW &_aR ) {
				const size_t sL = _aL.sFrom > _aL.sTo ? _aL.sFrom - _aL.sTo : _aL.sTo - _aL.sFrom;
				const size_t sR = _aR.sFrom > _aR.sTo ? _aR.sFrom - _aR.sTo : _aR.sTo - _aR.sFrom;
				return sL < sR;
			} );
			std::vector<std::vector<std::pair<size_t, size_t>>> vLanes;
			for ( auto & aArrow : m_vArrows ) {
				const size_t sLo = std::min( aArrow.sFrom, aArrow.sTo ), sHi = std::max( aArrow.sFrom, aArrow.sTo );
				size_t sLane = 0;
				for ( ; sLane < vLanes.size(); ++sLane ) {
					bool bFree = true;
					for ( const auto & pSpan : vLanes[sLane] ) {
						if ( !(sHi < pSpan.first || sLo > pSpan.second) ) {
							bFree = false;
							break;
						}
					}
					if ( bFree ) { break; }
				}
				if ( sLane == vLanes.size() ) { vLanes.emplace_back(); }
				vLanes[sLane].emplace_back( sLo, sHi );
				aArrow.iLane = int( sLane );
			}
		}
		catch ( ... ) { m_vArrows.clear(); }
	}

	/**
	 * Draws the arrows.
	 *
	 * \param _hDc The device context.
	 * \param _cCols The columns.
	 * \param _iTop The top of the first visible line.
	 * \param _iBottom The bottom of the list.
	 **/
	void CDisasmListingView::DrawArrows( HDC _hDc, const MX_COLUMNS &_cCols, int _iTop, int _iBottom ) const {
		const int iLh = LineHeight();
		const int iEnd = _cCols.iGutter - Scale( 2 );
		const int iStep = Scale( 5 );
		const int iMaxLanes = std::max( (_cCols.iGutter - Scale( 10 )) / std::max( iStep, 1 ), 1 );
		const size_t sPage = PageLines() + 1;
		auto fY = [&]( size_t _sLine ) -> int {
			if ( _sLine < m_sTop ) { return _iTop - 1; }
			if ( _sLine >= m_sTop + sPage ) { return _iBottom + 1; }
			return _iTop + int( _sLine - m_sTop ) * iLh + iLh / 2;
		};
		auto fVisible = [&]( size_t _sLine ) { return _sLine >= m_sTop && _sLine < m_sTop + sPage; };
		for ( int iPass = 0; iPass < 2; ++iPass ) {
			for ( const auto & aArrow : m_vArrows ) {
				const bool bActive = m_bHaveCaret && (aArrow.sFrom == m_sCaret || aArrow.sTo == m_sCaret);
				if ( bActive != (iPass == 1) ) { continue; }
				if ( aArrow.iLane >= iMaxLanes ) { continue; }
				const int iX = iEnd - Scale( 6 ) - aArrow.iLane * iStep;
				COLORREF crColor;
				if ( bActive ) { crColor = Colors().crAccent; }
				else if ( aArrow.sTo < aArrow.sFrom ) { crColor = Blend( Colors().crBack, RGB( 0xB0, 0x4A, 0x1E ), 0.6 ); }
				else { crColor = Blend( Colors().crBack, Colors().crText, aArrow.bConditional ? 0.38 : 0.6 ); }
				LSW_HPEN hpPen( PS_SOLID, bActive ? Scale( 2 ) : 1, crColor );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				const int iYFrom = fY( aArrow.sFrom ), iYTo = fY( aArrow.sTo );
				if ( fVisible( aArrow.sFrom ) ) {
					::MoveToEx( _hDc, iEnd, iYFrom, NULL );
					::LineTo( _hDc, iX, iYFrom );
				}
				else { ::MoveToEx( _hDc, iX, iYFrom, NULL ); }
				::MoveToEx( _hDc, iX, std::clamp( iYFrom, _iTop, _iBottom ), NULL );
				::LineTo( _hDc, iX, std::clamp( iYTo, _iTop, _iBottom ) );
				if ( fVisible( aArrow.sTo ) ) {
					::LineTo( _hDc, iEnd - Scale( 4 ), iYTo );
					const int iA = Scale( 4 );
					POINT pTri[3] = { { iEnd, iYTo }, { iEnd - iA - 1, iYTo - iA }, { iEnd - iA - 1, iYTo + iA } };
					LSW_SELECTOBJECT soBrush( _hDc, lsw::CBase::BrushCache().Brush( crColor ) );
					LSW_HPEN hpTri( PS_SOLID, 1, crColor );
					LSW_SELECTOBJECT soTri( _hDc, hpTri.hPen );
					::Polygon( _hDc, pTri, 3 );
				}
			}
		}
	}

	/**
	 * Gets the word (token) at a point.
	 *
	 * \param _iX The horizontal position.
	 * \param _sLine The line.
	 * \param _ui8Kind Receives the MX_DIS_TOKEN_KIND of the word.
	 * \return Returns the word, or an empty string.
	 **/
	std::wstring CDisasmListingView::WordAt( int _iX, size_t _sLine, uint8_t &_ui8Kind ) {
		_ui8Kind = MX_DTK_TEXT;
		if ( !m_pdvhHost ) { return std::wstring(); }
		CDisasmDocument::MX_LINE_TEXT ltText;
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		if ( !ddDoc.LineText( _sLine, ltText ) ) { return std::wstring(); }
		const MX_COLUMNS cCols = Columns();
		const int iCw = std::max( m_iCharW, 1 );
		const uint8_t ui8Kind = ddDoc.Lines()[_sLine].ui8Kind;
		if ( ui8Kind == CDisasmDocument::MX_LK_LABEL ) {
			std::wstring wsName = ltText.wsMnemonic;
			if ( !wsName.empty() && wsName.back() == L':' ) { wsName.pop_back(); }
			if ( _iX >= cCols.iBytes && _iX < cCols.iComment ) {
				_ui8Kind = MX_DTK_SYMBOL;
				return wsName;
			}
			return std::wstring();
		}
		if ( _iX >= cCols.iAddress && _iX < cCols.iAddress + int( ltText.wsAddress.size() ) * iCw ) {
			_ui8Kind = MX_DTK_ADDRESS_COLUMN;
			return ltText.wsAddress;
		}
		if ( _iX >= cCols.iMnemonic && _iX < cCols.iMnemonic + int( ltText.wsMnemonic.size() ) * iCw ) {
			if ( ui8Kind != CDisasmDocument::MX_LK_CODE ) { return std::wstring(); }
			_ui8Kind = MX_DTK_MNEMONIC;
			return ltText.wsMnemonic;
		}
		for ( const auto & dtTok : ltText.vTokens ) {
			const int iL = cCols.iOperands + int( dtTok.ui32Start ) * iCw, iR = iL + int( dtTok.ui32Length ) * iCw;
			if ( _iX < iL || _iX >= iR ) { continue; }
			if ( dtTok.ui8Kind == MX_DTK_SYMBOL || dtTok.ui8Kind == MX_DTK_ADDRESS || dtTok.ui8Kind == MX_DTK_REGISTER || dtTok.ui8Kind == MX_DTK_IMMEDIATE ) {
				_ui8Kind = dtTok.ui8Kind;
				return ltText.wsOperands.substr( dtTok.ui32Start, dtTok.ui32Length );
			}
		}
		if ( !ltText.wsComment.empty() ) {
			const int iComX = std::max( cCols.iComment, cCols.iOperands + int( ltText.wsOperands.size() + 2 ) * iCw ) + 2 * iCw;
			if ( _iX >= iComX ) {
				const size_t sAt = size_t( (_iX - iComX) / iCw );
				if ( sAt < ltText.wsComment.size() && NameChar( ltText.wsComment[sAt] ) ) {
					size_t sStart = sAt, sEnd = sAt;
					while ( sStart && NameChar( ltText.wsComment[sStart-1] ) ) { --sStart; }
					while ( sEnd < ltText.wsComment.size() && NameChar( ltText.wsComment[sEnd] ) ) { ++sEnd; }
					_ui8Kind = MX_DTK_SYMBOL;
					return ltText.wsComment.substr( sStart, sEnd - sStart );
				}
			}
		}
		return std::wstring();
	}

	/**
	 * Determines whether a character can be part of a name.
	 *
	 * \param _wcChar The character.
	 * \return Returns true for letters, digits, _, ., @, $, and ?.
	 **/
	bool CDisasmListingView::NameChar( wchar_t _wcChar ) {
		return (_wcChar >= L'a' && _wcChar <= L'z') || (_wcChar >= L'A' && _wcChar <= L'Z') || (_wcChar >= L'0' && _wcChar <= L'9') ||
			_wcChar == L'_' || _wcChar == L'.' || _wcChar == L'@' || _wcChar == L'$' || _wcChar == L'?' || _wcChar > 0x7F;
	}

	/**
	 * Shows the context menu.
	 *
	 * \param _iX The horizontal position in screen coordinates.
	 * \param _iY The vertical position in screen coordinates.
	 **/
	void CDisasmListingView::ShowMenu( int _iX, int _iY ) {
		if ( !m_pdvhHost || !m_bHaveCaret ) { return; }
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return; }
		try {
			uint64_t ui64Target = 0;
			const bool bTarget = CaretTarget( ui64Target );
			auto fItem = [&]( WORD _wId, const CSecureWString &_swsText, BYTE _bMods, WORD _wKey, bool _bEnabled ) {
				std::wstring wsText = _swsText;
				if ( _wKey ) {
					ACCEL aAccel = { BYTE( FVIRTKEY | _bMods ), _wKey, 0 };
					wsText.push_back( L'\t' );
					wsText += CHelpers::AccelToPrintable( aAccel, true );
				}
				::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? MF_ENABLED : MF_GRAYED), _wId, wsText.c_str() );
			};
			auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
			fItem( CDisassemblerLayout::MX_M_NAVIGATE_FOLLOW, _DEC_WS_11997849__Follow_Reference, 0, VK_RETURN, bTarget );
			fItem( CDisassemblerLayout::MX_M_NAVIGATE_XREFS, _DEC_WS_93131BB3_Show__Cross_References, 0, 'X', true );
			fSep();
			fItem( CDisassemblerLayout::MX_M_EDIT_RENAME, _DEC_WS_BE4D191C__Rename___, 0, 'N', true );
			fItem( CDisassemblerLayout::MX_M_EDIT_COMMENT, _DEC_WS_609308CF_Co_mment___, 0, VK_OEM_1, true );
			fSep();
			{
				const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
				const bool bPatchable = ddDoc.PatchTarget() != CDisasmSource::MX_PT_NONE;
				uint64_t ui64First = 0, ui64End = 0;
				const bool bSpan = SelectedSpan( ui64First, ui64End );
				fItem( CDisassemblerLayout::MX_M_EDIT_ASSEMBLE, _DEC_WS_F582AF0B_As_semble___, 0, VK_SPACE, bPatchable && ddDoc.CanAssemble() );
				fItem( CDisassemblerLayout::MX_M_EDIT_BYTES, _DEC_WS_CE80D3C3_Edit_B_ytes___, FCONTROL, 'E', bPatchable );
				fItem( CDisassemblerLayout::MX_M_EDIT_NOP, _DEC_WS_6C5562BF_Fill_with__NOPs, 0, 0, bPatchable && bSpan && ddDoc.CanAssemble() );
				fItem( CDisassemblerLayout::MX_M_EDIT_REVERT, _DEC_WS_1D9C2136_Re_vert_Change, 0, 0, bSpan && ddDoc.Patched( ui64First, size_t( std::min<uint64_t>( ui64End - ui64First, 0x10000 ) ) ) );
				fItem( CDisassemblerLayout::MX_M_EDIT_EXPORT_SELECTION, _DEC_WS_B58124E9_Export_Se_lection___, 0, 0, bSpan && ddDoc.Arch() != nullptr );
			}
			fSep();
			fItem( CDisassemblerLayout::MX_M_ANALYZE_CODE, _DEC_WS_3515F49D_Mark_as__Code, 0, 'C', true );
			fItem( CDisassemblerLayout::MX_M_ANALYZE_DATA, _DEC_WS_EFF33766_Mark_as__Data, 0, 'D', true );
			fItem( CDisassemblerLayout::MX_M_ANALYZE_FUNCTION, _DEC_WS_704F53F5_Create__Function, 0, 'P', true );
			fItem( CDisassemblerLayout::MX_M_ANALYZE_UNDEFINE, _DEC_WS_8CF71B62__Undefine, 0, 'U', true );
			if ( m_pdvhHost->DisasmDocument().Analysis().HasModes() ) { fItem( CDisassemblerLayout::MX_M_ANALYZE_SWITCH_MODE, _DEC_WS_4B192471_Switch_ARM__Thumb, 0, 'T', true ); }
			fSep();
			HMENU hOperand = ::CreatePopupMenu();
			if ( hOperand ) {
				auto fSub = [&]( HMENU _hSub, WORD _wId, const CSecureWString &_swsText, WORD _wKey ) {
					std::wstring wsText = _swsText;
					if ( _wKey ) {
						ACCEL aAccel = { BYTE( FVIRTKEY ), _wKey, 0 };
						wsText.push_back( L'\t' );
						wsText += CHelpers::AccelToPrintable( aAccel, true );
					}
					::AppendMenuW( _hSub, MF_STRING, _wId, wsText.c_str() );
				};
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_DEFAULT, _DEC_WS_EBB45285__Default, 0 );
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_HEX, _DEC_WS_473722EC__Hexadecimal, 'H' );
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_DECIMAL, _DEC_WS_DCF01BC3_D_ecimal, 'H' );
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_BINARY, _DEC_WS_418F9E48__Binary, 'B' );
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_CHAR, _DEC_WS_564B3DD8__Character, 'R' );
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_OFFSET, _DEC_WS_DE65BD9D__Offset, 'O' );
				fSub( hOperand, CDisassemblerLayout::MX_M_OPERAND_ENUM, _DEC_WS_6478DA56_E_numeration___, 'M' );
				::AppendMenuW( hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hOperand), CSecureWString( _DEC_WS_5A80DC1A_O_perand ).c_str() );
				HMENU hData = ::CreatePopupMenu();
				if ( hData ) {
					fSub( hData, CDisassemblerLayout::MX_M_DATA_BYTE, _DEC_WS_9415C7F5__Byte, 0 );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_WORD, _DEC_WS_CA24288A__Word, 0 );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_DWORD, _DEC_WS_75373EF4__Double_Word, 0 );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_QWORD, _DEC_WS_1DB2F10A__Quad_Word, 0 );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_FLOAT, _DEC_WS_AE71C104__Float, 0 );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_DOUBLE, _DEC_WS_049D763F_D_ouble, 0 );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_POINTER, _DEC_WS_3AEE3AF2__Pointer, 0 );
					::AppendMenuW( hData, MF_SEPARATOR, 0, NULL );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_STRING, _DEC_WS_19D1C5E4__String, 'A' );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_STRING16, _DEC_WS_D61E55BF__UTF_16_String, 0 );
					::AppendMenuW( hData, MF_SEPARATOR, 0, NULL );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_ARRAY, _DEC_WS_D3FD6B8F__Array___, VK_MULTIPLY );
					fSub( hData, CDisassemblerLayout::MX_M_DATA_UNDEFINE, _DEC_WS_F9019B2D_U_ndefine_Data, 0 );
					::AppendMenuW( hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hData), CSecureWString( _DEC_WS_D6FBB55D_D_ata ).c_str() );
				}
				fSep();
			}
			fItem( CDisassemblerLayout::MX_M_EDIT_COPY, _DEC_WS_7F5AA631_C_opy_Lines, FCONTROL, 'C', true );
			fItem( CDisassemblerLayout::MX_M_EDIT_COPY_ADDRESS, _DEC_WS_43FCD42E_Copy__Address, 0, 0, true );
			const UINT uiCmd = UINT( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, _iX, _iY, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			if ( uiCmd ) { m_pdvhHost->RunCommand( WORD( uiCmd ) ); }
		}
		catch ( ... ) { ::DestroyMenu( hMenu ); }
	}

	/**
	 * Draws the view.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmListingView::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const MX_COLUMNS cCols = Columns();
		const int iW = int( _rClient.Width() ), iH = int( _rClient.Height() );
		const int iHeaderH = HeaderHeight();
		const int iTitleH = Scale( 34 );
		::SetBkMode( _hDc, TRANSPARENT );

		LSW_RECT rTitle = _rClient;
		rTitle.bottom = iTitleH;
		std::wstring wsTitle = m_swsHeader[0];
		const CSecureWString swsFunc = CaretFunction();
		if ( !swsFunc.empty() ) {
			wsTitle.push_back( L' ' );
			wsTitle.push_back( wchar_t( 0x2014 ) );
			wsTitle.push_back( L' ' );
			wsTitle += swsFunc;
		}
		LSW_RECT rText = rTitle;
		rText.left = Scale( 14 );
		rText.right = iW - Scale( 14 );
		Text( _hDc, wsTitle.c_str(), rText, MX_F_HEADING, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		if ( m_pdvhHost && m_pdvhHost->DisasmDocument().Source() ) {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			std::wstring wsSub = ddDoc.Space().swsName;
			wsSub.push_back( L' ' );
			wsSub.push_back( wchar_t( 0x00B7 ) );
			wsSub.push_back( L' ' );
			wsSub += ddDoc.AddressText( ddDoc.Space().ui64First, true );
			wsSub.push_back( wchar_t( 0x2013 ) );
			wsSub += ddDoc.AddressText( ddDoc.Space().Last(), true );
			Text( _hDc, wsSub.c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		}

		LSW_RECT rCols = _rClient;
		rCols.top = iTitleH;
		rCols.bottom = iHeaderH;
		::FillRect( _hDc, &rCols, lsw::CBase::BrushCache().Brush( cColors.crPanel ) );
		{
			LSW_RECT rLine = rCols;
			rLine.top = rCols.bottom - 1;
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			rLine.top = rCols.top;
			rLine.bottom = rCols.top + 1;
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		}
		auto fHead = [&]( const CSecureWString &_swsText, int _iX ) {
			LSW_RECT rHead = rCols;
			rHead.left = _iX;
			Text( _hDc, _swsText.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		};
		fHead( m_swsHeader[1], cCols.iAddress );
		if ( cCols.iBytes != cCols.iStack ) { fHead( m_swsHeader[5], cCols.iStack ); }
		if ( m_bBytes ) { fHead( m_swsHeader[2], cCols.iBytes ); }
		fHead( m_swsHeader[3], cCols.iMnemonic );
		fHead( m_swsHeader[4], cCols.iComment );

		const size_t sTotal = TotalLines();
		if ( !m_pdvhHost || !sTotal ) {
			LSW_RECT rEmpty = _rClient;
			rEmpty.top = iHeaderH + (iH - iHeaderH) / 2 - Scale( 60 );
			rEmpty.bottom = rEmpty.top + Scale( 48 );
			Icon( _hDc, wchar_t( 0xE943 ), rEmpty, cColors.crDisabled );
			rEmpty.top = rEmpty.bottom + Scale( 6 );
			rEmpty.bottom = rEmpty.top + FontHeight( MX_F_HEADING ) + Scale( 4 );
			Text( _hDc, m_swsEmpty[0].c_str(), rEmpty, MX_F_HEADING, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			rEmpty.top = rEmpty.bottom + Scale( 2 );
			rEmpty.bottom = rEmpty.top + FontHeight( MX_F_NORMAL ) + Scale( 4 );
			Text( _hDc, m_swsEmpty[1].c_str(), rEmpty, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			return;
		}

		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const auto & vLines = ddDoc.Lines();
		const int iLh = LineHeight();
		const int iFontH = FontHeight( MX_F_MONO );
		const int iTextOff = (iLh - iFontH) / 2;
		const int iCw = std::max( m_iCharW, 1 );
		const size_t sVisible = size_t( (iH - iHeaderH + iLh - 1) / std::max( iLh, 1 ) );
		const size_t sLast = std::min( sTotal, m_sTop + sVisible + 1 );
		if ( m_bArrows ) { BuildArrows( sLast ); }
		else { m_vArrows.clear(); }

		uint64_t ui64Pc = 0;
		size_t sPcLine = SIZE_MAX;
		bool bExact = false;
		if ( m_pdvhHost->CurrentInstruction( ui64Pc, bExact ) ) { sPcLine = ddDoc.LineOf( ui64Pc ); }
		const size_t sSelLo = std::min( m_sCaret, m_sAnchor ), sSelHi = std::max( m_sCaret, m_sAnchor );
		const COLORREF crBytes = Blend( cColors.crText, cColors.crBack, 0.5 );
		const COLORREF crPatched = RGB( 0xD2, 0x3F, 0x3F );
		const bool bAnyPatches = !ddDoc.Patches().Patches().empty();
		const COLORREF crHighlight = HighlightColor();
		const std::wstring & wsHighlight = m_pdvhHost->HighlightWord();
		auto fMatch = [&]( const std::wstring &_wsText, uint8_t _ui8Kind ) { return !wsHighlight.empty() && m_pdvhHost->HighlightMatches( _wsText, _ui8Kind ); };

		LSW_SELECTOBJECT soFont( _hDc, Font( MX_F_MONO ) );
		auto fOut = [&]( int _iX, int _iY, const std::wstring &_wsText, COLORREF _crColor ) {
			if ( _wsText.empty() ) { return; }
			::SetTextColor( _hDc, _crColor );
			::ExtTextOutW( _hDc, _iX, _iY + iTextOff, 0, NULL, _wsText.c_str(), UINT( _wsText.size() ), NULL );
		};
		auto fMark = [&]( int _iX, int _iY, size_t _sChars ) {
			LSW_RECT rMark;
			rMark.left = _iX - 1;
			rMark.right = _iX + int( _sChars ) * iCw + 1;
			rMark.top = _iY + 1;
			rMark.bottom = _iY + iLh - 1;
			::FillRect( _hDc, &rMark, lsw::CBase::BrushCache().Brush( crHighlight ) );
		};

		CDisasmDocument::MX_LINE_TEXT ltText;
		for ( size_t I = m_sTop; I < sLast; ++I ) {
			const int iY = iHeaderH + int( I - m_sTop ) * iLh;
			LSW_RECT rRow;
			rRow.left = 0;
			rRow.right = iW;
			rRow.top = iY;
			rRow.bottom = iY + iLh;
			const bool bSel = m_bHaveCaret && I >= sSelLo && I <= sSelHi;
			COLORREF crRow = CLR_INVALID;
			if ( bSel ) { crRow = m_bFocused ? cColors.crSelected : Blend( cColors.crBack, cColors.crSelected, 0.55 ); }
			else if ( I == sPcLine ) { crRow = RGB( 0xFF, 0xF4, 0xCC ); }
			else if ( I == m_sHot ) { crRow = Blend( cColors.crBack, cColors.crHover, 0.6 ); }
			if ( crRow != CLR_INVALID ) {
				LSW_RECT rFill = rRow;
				rFill.left = cCols.iGutter;
				::FillRect( _hDc, &rFill, lsw::CBase::BrushCache().Brush( crRow ) );
			}
			if ( I == sPcLine ) {
				LSW_RECT rPc = rRow;
				rPc.left = cCols.iGutter;
				rPc.right = cCols.iGutter + Scale( 3 );
				::FillRect( _hDc, &rPc, lsw::CBase::BrushCache().Brush( RGB( 0xE0, 0x9B, 0x00 ) ) );
			}
			if ( m_bHaveCaret && I == m_sCaret && m_bFocused ) {
				LSW_RECT rCaret = rRow;
				rCaret.left = cCols.iGutter + (I == sPcLine ? Scale( 3 ) : 0);
				rCaret.right = rCaret.left + Scale( 2 );
				::FillRect( _hDc, &rCaret, lsw::CBase::BrushCache().Brush( cColors.crAccent ) );
			}
			if ( !ddDoc.LineText( I, ltText ) ) { continue; }
			const uint8_t ui8Kind = vLines[I].ui8Kind;
			switch ( ui8Kind ) {
				case CDisasmDocument::MX_LK_SEPARATOR : {
					LSW_RECT rRule = rRow;
					rRule.left = cCols.iAddress;
					rRule.right = iW - Scale( 14 );
					rRule.top = iY + iLh / 2;
					rRule.bottom = rRule.top + 1;
					::FillRect( _hDc, &rRule, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
					break;
				}
				case CDisasmDocument::MX_LK_LABEL : {
					fOut( cCols.iAddress, iY, ltText.wsAddress, cColors.crSubtle );
					std::wstring wsName = ltText.wsMnemonic;
					if ( !wsName.empty() && wsName.back() == L':' ) { wsName.pop_back(); }
					LSW_RECT rLabel = rRow;
					rLabel.left = cCols.iBytes;
					rLabel.right = cCols.iComment - Scale( 8 );
					if ( fMatch( wsName, MX_DTK_SYMBOL ) ) {
						LSW_RECT rMark = rLabel;
						rMark.right = rMark.left + TextWidth( _hDc, ltText.wsMnemonic.c_str(), MX_F_BOLD ) + 2;
						rMark.top += 1;
						rMark.bottom -= 1;
						::FillRect( _hDc, &rMark, lsw::CBase::BrushCache().Brush( crHighlight ) );
					}
					Text( _hDc, ltText.wsMnemonic.c_str(), rLabel, MX_F_BOLD, LabelColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
					if ( !ltText.wsComment.empty() ) {
						LSW_RECT rCom = rRow;
						rCom.left = cCols.iComment;
						rCom.right = iW - Scale( 8 );
						std::wstring wsCom( { L';', L' ' } );
						wsCom += ltText.wsComment;
						Text( _hDc, wsCom.c_str(), rCom, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
					}
					::SelectObject( _hDc, Font( MX_F_MONO ) );
					break;
				}
				case CDisasmDocument::MX_LK_GAP : {
					fOut( cCols.iAddress, iY, ltText.wsAddress, cColors.crDisabled );
					std::wstring wsCom( { L';', L' ' } );
					wsCom += ltText.wsComment;
					fOut( cCols.iMnemonic, iY, wsCom, cColors.crDisabled );
					break;
				}
				default : {
					const bool bPatched = bAnyPatches && ddDoc.Patched( vLines[I].ui64Address, size_t( std::min<uint64_t>( vLines[I].ui64Size, 64 ) ) );
					if ( bPatched ) {
						LSW_RECT rPatch = rRow;
						rPatch.left = cCols.iGutter + Scale( 4 );
						rPatch.right = rPatch.left + Scale( 3 );
						::FillRect( _hDc, &rPatch, lsw::CBase::BrushCache().Brush( crPatched ) );
					}
					if ( fMatch( ltText.wsAddress, MX_DTK_ADDRESS_COLUMN ) ) { fMark( cCols.iAddress, iY, ltText.wsAddress.size() ); }
					fOut( cCols.iAddress, iY, ltText.wsAddress, cColors.crSubtle );
					if ( cCols.iBytes != cCols.iStack && !ltText.wsStack.empty() ) {
						LSW_RECT rStack = rRow;
						rStack.left = cCols.iStack;
						rStack.right = cCols.iBytes - iCw;
						Text( _hDc, ltText.wsStack.c_str(), rStack, MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
						::SelectObject( _hDc, Font( MX_F_MONO ) );
					}
					if ( m_bBytes && !ltText.wsBytes.empty() ) {
						LSW_RECT rBytes = rRow;
						rBytes.left = cCols.iBytes;
						rBytes.right = cCols.iMnemonic - iCw;
						Text( _hDc, ltText.wsBytes.c_str(), rBytes, MX_F_MONO, bPatched ? crPatched : crBytes, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
						::SelectObject( _hDc, Font( MX_F_MONO ) );
					}
					const bool bDirective = ui8Kind != CDisasmDocument::MX_LK_CODE;
					if ( !bDirective && fMatch( ltText.wsMnemonic, MX_DTK_MNEMONIC ) ) { fMark( cCols.iMnemonic, iY, ltText.wsMnemonic.size() ); }
					fOut( cCols.iMnemonic, iY, ltText.wsMnemonic, bDirective ? cColors.crSubtle : MnemonicColor( ltText.ui8Highlight, ltText.bUndocumented ) );
					size_t sPos = 0;
					for ( const auto & dtTok : ltText.vTokens ) {
						if ( dtTok.ui32Start > sPos && dtTok.ui32Start <= ltText.wsOperands.size() ) {
							fOut( cCols.iOperands + int( sPos ) * iCw, iY, ltText.wsOperands.substr( sPos, dtTok.ui32Start - sPos ), cColors.crText );
						}
						if ( dtTok.ui32Start >= ltText.wsOperands.size() ) { break; }
						const std::wstring wsTok = ltText.wsOperands.substr( dtTok.ui32Start, dtTok.ui32Length );
						if ( fMatch( wsTok, dtTok.ui8Kind ) ) { fMark( cCols.iOperands + int( dtTok.ui32Start ) * iCw, iY, wsTok.size() ); }
						fOut( cCols.iOperands + int( dtTok.ui32Start ) * iCw, iY, wsTok, TokenColor( dtTok.ui8Kind ) );
						sPos = dtTok.ui32Start + wsTok.size();
					}
					if ( sPos < ltText.wsOperands.size() ) {
						fOut( cCols.iOperands + int( sPos ) * iCw, iY, ltText.wsOperands.substr( sPos ), cColors.crText );
					}
					if ( !ltText.wsComment.empty() ) {
						const int iComX = std::max( cCols.iComment, cCols.iOperands + int( ltText.wsOperands.size() + 2 ) * iCw );
						std::wstring wsCom( { L';', L' ' } );
						wsCom += ltText.wsComment;
						if ( !wsHighlight.empty() && wsHighlight.size() <= ltText.wsComment.size() && fMatch( wsHighlight, MX_DTK_SYMBOL ) ) {
							for ( size_t sAt = ltText.wsComment.find( wsHighlight ); sAt != std::wstring::npos; sAt = ltText.wsComment.find( wsHighlight, sAt + 1 ) ) {
								const size_t sEnd = sAt + wsHighlight.size();
								if ( (sAt && NameChar( ltText.wsComment[sAt-1] )) || (sEnd < ltText.wsComment.size() && NameChar( ltText.wsComment[sEnd] )) ) { continue; }
								fMark( iComX + int( sAt + 2 ) * iCw, iY, wsHighlight.size() );
							}
						}
						fOut( iComX, iY, wsCom, ltText.bUserComment ? CommentColor() : cColors.crSubtle );
					}
				}
			}
		}
		if ( m_bArrows ) { DrawArrows( _hDc, cCols, iHeaderH, iH ); }
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		ScrollTo( m_sTop );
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
	CWidget::LSW_HANDLED CDisasmListingView::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const size_t sPage = PageLines();
		size_t sNew = m_sTop;
		switch ( _uScrollType ) {
			case SB_LINEUP : { sNew = sNew ? sNew - 1 : 0; break; }
			case SB_LINEDOWN : { sNew = sNew + 1; break; }
			case SB_PAGEUP : { sNew = sNew > sPage ? sNew - sPage : 0; break; }
			case SB_PAGEDOWN : { sNew = sNew + sPage; break; }
			case SB_TOP : { sNew = 0; break; }
			case SB_BOTTOM : { sNew = TotalLines(); break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { sNew = size_t( std::max( siInfo.nTrackPos, 0 ) ); }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		ScrollTo( sNew );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEWHEEL.
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::MouseWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		const int iDelta = GET_WHEEL_DELTA_WPARAM( _dwVirtKeys );
		UINT uiLines = 3;
		::SystemParametersInfoW( SPI_GETWHEELSCROLLLINES, 0, &uiLines, 0 );
		if ( uiLines == WHEEL_PAGESCROLL ) { uiLines = UINT( PageLines() ); }
		const int iMove = ::MulDiv( -iDelta, int( std::max<UINT>( uiLines, 1 ) ), WHEEL_DELTA );
		if ( iMove < 0 ) { ScrollTo( m_sTop > size_t( -iMove ) ? m_sTop - size_t( -iMove ) : 0 ); }
		else { ScrollTo( m_sTop + size_t( iMove ) ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const size_t sLine = LineAt( _pCursorPos.y );
		if ( sLine == SIZE_MAX ) { return LSW_H_HANDLED; }
		MoveCaret( sLine, (_dwVirtKeys & MK_SHIFT) != 0, true );
		if ( m_pdvhHost ) {
			uint8_t ui8Kind = MX_DTK_TEXT;
			const std::wstring wsWord = WordAt( _pCursorPos.x, sLine, ui8Kind );
			m_pdvhHost->SetHighlight( wsWord, ui8Kind );
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDBLCLK.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		const size_t sLine = LineAt( _pCursorPos.y );
		if ( sLine == SIZE_MAX || !m_pdvhHost ) { return LSW_H_HANDLED; }
		MoveCaret( sLine, false, true );
		m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_NAVIGATE_FOLLOW );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sLine = LineAt( _pCursorPos.y );
		if ( (_dwVirtKeys & MK_LBUTTON) && sLine != SIZE_MAX && sLine != m_sCaret ) {
			MoveCaret( sLine, true, true );
		}
		if ( sLine != m_sHot ) {
			m_sHot = sLine;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::MouseLeave() {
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
	CWidget::LSW_HANDLED CDisasmListingView::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( !m_pdvhHost ) { return LSW_H_CONTINUE; }
		const bool bCtrl = ::GetKeyState( VK_CONTROL ) < 0;
		const bool bShift = ::GetKeyState( VK_SHIFT ) < 0;
		const bool bAlt = ::GetKeyState( VK_MENU ) < 0;
		const size_t sTotal = TotalLines();
		const size_t sPage = PageLines();
		if ( bAlt ) { return LSW_H_CONTINUE; }
		switch ( _uiKeyCode ) {
			case VK_UP : { if ( sTotal ) { MoveCaret( m_sCaret ? m_sCaret - 1 : 0, bShift, true ); } return LSW_H_HANDLED; }
			case VK_DOWN : { if ( sTotal ) { MoveCaret( m_sCaret + 1, bShift, true ); } return LSW_H_HANDLED; }
			case VK_PRIOR : {
				if ( sTotal ) {
					ScrollTo( m_sTop > sPage ? m_sTop - sPage : 0 );
					MoveCaret( m_sCaret > sPage ? m_sCaret - sPage : 0, bShift, true );
				}
				return LSW_H_HANDLED;
			}
			case VK_NEXT : {
				if ( sTotal ) {
					ScrollTo( m_sTop + sPage );
					MoveCaret( m_sCaret + sPage, bShift, true );
				}
				return LSW_H_HANDLED;
			}
			case VK_HOME : { if ( sTotal ) { MoveCaret( 0, bShift, true ); } return LSW_H_HANDLED; }
			case VK_END : { if ( sTotal ) { MoveCaret( sTotal - 1, bShift, true ); } return LSW_H_HANDLED; }
			case VK_RETURN : { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_NAVIGATE_FOLLOW ); return LSW_H_HANDLED; }
			case VK_ESCAPE : { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_NAVIGATE_BACK ); return LSW_H_HANDLED; }
			case VK_OEM_1 : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_EDIT_COMMENT ); } return LSW_H_HANDLED; }
			case 'C' : { m_pdvhHost->RunCommand( bCtrl ? WORD( CDisassemblerLayout::MX_M_EDIT_COPY ) : WORD( CDisassemblerLayout::MX_M_ANALYZE_CODE ) ); return LSW_H_HANDLED; }
			case 'D' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_ANALYZE_DATA ); } return LSW_H_HANDLED; }
			case 'P' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_ANALYZE_FUNCTION ); } return LSW_H_HANDLED; }
			case 'U' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_ANALYZE_UNDEFINE ); } return LSW_H_HANDLED; }
			case 'T' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_ANALYZE_SWITCH_MODE ); } return LSW_H_HANDLED; }
			case 'N' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_EDIT_RENAME ); } return LSW_H_HANDLED; }
			case 'G' : { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_NAVIGATE_GOTO ); return LSW_H_HANDLED; }
			case VK_SPACE : { if ( !bCtrl && !bShift ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_EDIT_ASSEMBLE ); } return LSW_H_HANDLED; }
			case 'X' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_NAVIGATE_XREFS ); } return LSW_H_HANDLED; }
			case 'H' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_OPERAND_TOGGLE ); } return LSW_H_HANDLED; }
			case 'B' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_OPERAND_BINARY ); } return LSW_H_HANDLED; }
			case 'R' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_OPERAND_CHAR ); } return LSW_H_HANDLED; }
			case 'O' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_OPERAND_OFFSET ); } return LSW_H_HANDLED; }
			case 'M' : { if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_OPERAND_ENUM ); } return LSW_H_HANDLED; }
			case VK_MULTIPLY : { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_DATA_ARRAY ); return LSW_H_HANDLED; }
			case '8' : {
				if ( bShift && !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_DATA_ARRAY ); }
				return LSW_H_HANDLED;
			}
			case 'A' : {
				if ( bCtrl && sTotal ) {
					m_sAnchor = 0;
					MoveCaret( sTotal - 1, true, true );
				}
				else if ( !bCtrl ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_DATA_STRING ); }
				return LSW_H_HANDLED;
			}
			default : { return LSW_H_CONTINUE; }
		}
	}

	/**
	 * Gets the addresses the selected lines cover, from the first byte of the first line to the end of the last.
	 *
	 * \param _ui64First Receives the first address.
	 * \param _ui64End Receives one past the last address.
	 * \return Returns true if the selection covers at least one byte.
	 **/
	bool CDisasmListingView::SelectedSpan( uint64_t &_ui64First, uint64_t &_ui64End ) const {
		_ui64First = _ui64End = 0;
		if ( !m_pdvhHost || !m_bHaveCaret ) { return false; }
		const auto & vLines = m_pdvhHost->DisasmDocument().Lines();
		const size_t sLo = std::min( m_sCaret, m_sAnchor ), sHi = std::min( std::max( m_sCaret, m_sAnchor ), vLines.size() ? vLines.size() - 1 : 0 );
		bool bAny = false;
		for ( size_t I = sLo; I <= sHi && I < vLines.size(); ++I ) {
			const CDisasmDocument::MX_LINE & lLine = vLines[I];
			if ( !lLine.ui64Size || lLine.ui8Kind == CDisasmDocument::MX_LK_GAP ) { continue; }
			if ( !bAny ) {
				_ui64First = lLine.ui64Address;
				bAny = true;
			}
			_ui64First = std::min( _ui64First, lLine.ui64Address );
			_ui64End = std::max( _ui64End, lLine.ui64Address + lLine.ui64Size );
		}
		return bAny && _ui64End > _ui64First;
	}

	/**
	 * Handles WM_CONTEXTMENU.
	 *
	 * \param _pwControl The control.
	 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
	 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmListingView::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		if ( _iX == -1 && _iY == -1 ) {
			POINT pPt = { Columns().iMnemonic, HeaderHeight() + int( (m_sCaret >= m_sTop ? m_sCaret - m_sTop : 0) + 1 ) * LineHeight() };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		else {
			POINT pPt = { _iX, _iY };
			::ScreenToClient( Wnd(), &pPt );
			const size_t sLine = LineAt( pPt.y );
			if ( sLine != SIZE_MAX && (sLine < std::min( m_sCaret, m_sAnchor ) || sLine > std::max( m_sCaret, m_sAnchor )) ) { MoveCaret( sLine, false, true ); }
		}
		ShowMenu( _iX, _iY );
		return LSW_H_HANDLED;
	}

}	// namespace mx
