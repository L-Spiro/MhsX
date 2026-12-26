#include "MXPeExceptionsPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <set>

namespace mx {

	namespace {

		typedef CPeExceptions											X;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		void															AppendLower( std::wstring &_wsOut, const std::wstring &_wsText ) {
			for ( wchar_t wcChar : _wsText ) { _wsOut.push_back( (wcChar >= L'A' && wcChar <= L'Z') ? wchar_t( wcChar + 32 ) : wcChar ); }
			_wsOut.push_back( L' ' );
		}

	}

	// == CPeExceptionDiagram.
	/**
	 * Sets what is drawn.
	 *
	 * \param _ui32Mode The mode (MX_MODE).
	 * \param _dData The data.
	 **/
	void CPeExceptionDiagram::SetData( uint32_t _ui32Mode, const MX_DATA &_dData ) {
		m_ui32Mode = _ui32Mode;
		m_dData = _dData;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the fill and border colors of a stack item.
	 *
	 * \param _ui32Kind The kind (CPeExceptions::MX_STACK_KIND).
	 * \param _crFill Receives the fill color.
	 * \param _crBorder Receives the border color.
	 **/
	void CPeExceptionDiagram::StackColors( uint32_t _ui32Kind, COLORREF &_crFill, COLORREF &_crBorder ) {
		const MX_COLORS & cColors = Colors();
		COLORREF crTint = cColors.crBorder;
		switch ( _ui32Kind ) {
			case X::MX_SK_ALLOCATION : { crTint = cColors.crAccent; break; }
			case X::MX_SK_GPR : { crTint = cColors.crGood; break; }
			case X::MX_SK_SIMD : { crTint = RGB( 0x8E, 0x6C, 0xD9 ); break; }
			case X::MX_SK_RETURN : { crTint = cColors.crSubtle; break; }
			case X::MX_SK_MACHINE_FRAME : { crTint = cColors.crWarning; break; }
			default : { crTint = cColors.crDisabled; }
		}
		_crFill = Blend( cColors.crBack, crTint, _ui32Kind == X::MX_SK_UNKNOWN ? 0.04 : 0.14 );
		_crBorder = Blend( cColors.crBack, crTint, 0.45 );
	}

	/**
	 * Gets the color of a segment.
	 *
	 * \param _ui32Kind The kind (CPeExceptions::MX_SEGMENT_KIND).
	 * \return Returns the color.
	 **/
	COLORREF CPeExceptionDiagram::SegmentColor( uint32_t _ui32Kind ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui32Kind ) {
			case X::MX_SG_RECORD : { return cColors.crAccent; }
			case X::MX_SG_HEADER : { return RGB( 0x3F, 0x9C, 0xC8 ); }
			case X::MX_SG_OPERATION : { return cColors.crGood; }
			case X::MX_SG_OPERAND : { return RGB( 0x6A, 0xA8, 0x6A ); }
			case X::MX_SG_PADDING : { return cColors.crDisabled; }
			case X::MX_SG_HANDLER : { return cColors.crWarning; }
			case X::MX_SG_CHAIN : { return RGB( 0x8E, 0x6C, 0xD9 ); }
			case X::MX_SG_LSDA : { return RGB( 0xC8, 0x6A, 0x3F ); }
			default : { return RGB( 0x3F, 0x9C, 0xC8 ); }
		}
	}

	/**
	 * Lays out and optionally draws the content.
	 *
	 * \param _hDc The device context, or NULL to measure only.
	 * \param _iWidth The width.
	 * \return Returns the height of the content.
	 **/
	int CPeExceptionDiagram::Render( HDC _hDc, int _iWidth ) const {
		const MX_COLORS & cColors = Colors();
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iNormalH = FontHeight( MX_F_NORMAL );
		const int iBoldH = FontHeight( MX_F_BOLD );
		const int iMonoH = FontHeight( MX_F_MONO );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fText = [&]( const CSecureWString &_swsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			if ( _hDc ) { Text( _hDc, _swsText.c_str(), _rRect, _fFont, _crColor, _uiFormat ); }
		};
		if ( !m_dData.bValid ) {
			const int iH = iSmallH * 3 + Scale( 8 );
			fText( m_dData.swsMessage, LSW_RECT( 0, 0, _iWidth, iH ), MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return iH;
		}
		if ( m_ui32Mode == MX_M_STACK ) {
			const int iLabelW = Scale( 92 );
			const int iGap = Scale( 4 );
			int iY = 0;
			for ( size_t I = 0; I < m_dData.vStack.size(); ++I ) {
				const auto & aItem = m_dData.vStack[I];
				const bool bTall = aItem.ui32Kind == X::MX_SK_ALLOCATION && aItem.ui32Size >= 32;
				const int iRowH = bTall ? (iNormalH + iSmallH + Scale( 14 )) : (iNormalH + Scale( 12 ));
				if ( _hDc ) {
					const CSecureWString swsOff = _DEC_WS_316929A7_RSP___ + CPeFormat::Hex( aItem.ui32Offset, 2 );
					fText( swsOff, LSW_RECT( 0, iY, iLabelW, iY + iRowH ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
					COLORREF crFill, crBorder;
					StackColors( aItem.ui32Kind, crFill, crBorder );
					LSW_RECT rBox( iLabelW, iY, _iWidth, iY + iRowH );
					FillRoundRect( _hDc, rBox, Scale( 4 ), crFill, crBorder, true );
					LSW_RECT rIn( rBox.left + Scale( 10 ), rBox.top, rBox.right - Scale( 10 ), rBox.bottom );
					const CSecureWString swsSize = CPeFormat::Dec( aItem.ui32Size ) + (aItem.ui32Size == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes);
					if ( bTall ) {
						LSW_RECT rTop( rIn.left, rIn.top + Scale( 6 ), rIn.right, rIn.top + Scale( 6 ) + iNormalH );
						fText( CSecureWString( aItem.wsLabel ), rTop, MX_F_BOLD, cColors.crText, uiLine );
						LSW_RECT rSize( rIn.left, rTop.bottom + Scale( 2 ), rIn.right, rTop.bottom + Scale( 2 ) + iSmallH );
						fText( swsSize, rSize, MX_F_SMALL, cColors.crSubtle, uiLine );
					}
					else {
						fText( CSecureWString( aItem.wsLabel ) + _DEC_WS_E96CCF45__ + CPeFormat::Dash() + _DEC_WS_E96CCF45__ + swsSize, rIn, MX_F_NORMAL, aItem.ui32Kind == X::MX_SK_UNKNOWN ? cColors.crSubtle : cColors.crText, uiLine );
					}
					if ( m_dData.bFramePointer && m_dData.ui32FramePointer >= aItem.ui32Offset && m_dData.ui32FramePointer < aItem.ui32Offset + aItem.ui32Size ) {
						const int iMarkY = rBox.top + int( int64_t( rBox.bottom - rBox.top ) * (m_dData.ui32FramePointer - aItem.ui32Offset) / std::max<uint32_t>( aItem.ui32Size, 1 ) );
						LSW_RECT rMark( rBox.left, iMarkY, rBox.right, iMarkY + Scale( 2 ) );
						::FillRect( _hDc, &rMark, lsw::CBase::BrushCache().Brush( cColors.crAccent ) );
						const CSecureWString swsFp = m_dData.swsFrameRegister + _DEC_WS_35266139____RSP___ + CPeFormat::Hex( m_dData.ui32FramePointer, 2 );
						LSW_RECT rFp( rBox.left, iMarkY + Scale( 2 ), rBox.right - Scale( 8 ), iMarkY + Scale( 2 ) + iSmallH );
						fText( swsFp, rFp, MX_F_SMALL, cColors.crAccent, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX );
					}
				}
				iY += iRowH + iGap;
			}
			if ( m_dData.bFramePointer && m_dData.ui32FramePointer >= m_dData.ui32StackSize + 8 ) {
				fText( m_dData.swsFrameRegister + _DEC_WS_35266139____RSP___ + CPeFormat::Hex( m_dData.ui32FramePointer, 2 ) + _DEC_WS_DA21ACE6___above_the_return_address_, LSW_RECT( 0, iY, _iWidth, iY + iSmallH ), MX_F_SMALL, cColors.crAccent, uiLine );
				iY += iSmallH + iGap;
			}
			return std::max( iY - iGap, 0 );
		}

		const int iChip = std::max( Scale( 22 ), iMonoH + Scale( 6 ) );
		const int iStep = iChip + Scale( 3 );
		const int iLabelW = std::clamp( _iWidth / 3, Scale( 120 ), Scale( 240 ) );
		const int iChipsX = iLabelW + Scale( 8 );
		const int iPerRow = std::max( (_iWidth - iChipsX) / iStep, 4 );
		int iY = 0;
		for ( size_t B = 0; B < m_dData.vBlocks.size(); ++B ) {
			const MX_BLOCK & bBlock = m_dData.vBlocks[B];
			if ( B ) { iY += Scale( 14 ); }
			const LSW_RECT rTitle( 0, iY, _iWidth, iY + iBoldH );
			fText( bBlock.swsTitle, rTitle, MX_F_BOLD, cColors.crText, uiLine );
			if ( _hDc ) {
				const int iTitleW = TextWidth( _hDc, bBlock.swsTitle.c_str(), MX_F_BOLD );
				fText( bBlock.swsNote, LSW_RECT( iTitleW + Scale( 10 ), iY, _iWidth, iY + iBoldH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			}
			iY += iBoldH + Scale( 8 );
			for ( auto & aSeg : bBlock.vSegments ) {
				const uint32_t ui32Shown = std::min<uint32_t>( aSeg.ui32Size, 64 );
				const int iRows = std::max( int( (ui32Shown + iPerRow - 1) / iPerRow ), 1 );
				const int iRowH = iRows * iStep + (aSeg.ui32Size > ui32Shown ? iSmallH : 0);
				const COLORREF crSeg = SegmentColor( aSeg.ui32Kind );
				if ( _hDc ) {
					LSW_RECT rBar( 0, iY, Scale( 3 ), iY + iRowH - Scale( 3 ) );
					::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( crSeg ) );
					LSW_RECT rLabel( Scale( 10 ), iY, iLabelW, iY + iChip );
					fText( CSecureWString( aSeg.wsLabel ), rLabel, aSeg.ui32Kind == X::MX_SG_OPERAND || aSeg.ui32Kind == X::MX_SG_PADDING ? MX_F_SMALL : MX_F_NORMAL,
						aSeg.ui32Kind == X::MX_SG_PADDING ? cColors.crSubtle : cColors.crText, uiLine );
					for ( uint32_t I = 0; I < ui32Shown; ++I ) {
						const size_t sIdx = size_t( aSeg.ui32Start ) + I;
						const int iX = iChipsX + int( I % uint32_t( iPerRow ) ) * iStep;
						const int iCy = iY + int( I / uint32_t( iPerRow ) ) * iStep;
						LSW_RECT rChip( iX, iCy, iX + iChip, iCy + iChip );
						const bool bHave = sIdx < bBlock.vBytes.size();
						FillRoundRect( _hDc, rChip, Scale( 3 ), Blend( cColors.crBack, crSeg, 0.16 ), Blend( cColors.crBack, crSeg, 0.5 ), true );
						const CSecureWString swsByte = bHave ? CSecureWString( CPeFormat::Hex( bBlock.vBytes[sIdx], 2 ).substr( 2 ) ) : _DEC_WS_AF6115FE___;
						fText( swsByte, rChip, MX_F_MONO, bHave ? cColors.crText : cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
					}
					if ( aSeg.ui32Size > ui32Shown ) {
						LSW_RECT rMore( iChipsX, iY + iRows * iStep, _iWidth, iY + iRows * iStep + iSmallH );
						fText( CSecureWString( 1, wchar_t( 0x2026 ) ) + _DEC_WS_E96CCF45__ + CPeFormat::Dec( aSeg.ui32Size - ui32Shown ) + _DEC_WS_0D34BBC4__more_bytes, rMore, MX_F_SMALL, cColors.crSubtle, uiLine );
					}
				}
				iY += iRowH + Scale( 2 );
			}
		}
		return iY;
	}

	// == CPeExceptionsPage.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeExceptionsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_sSelEntry = SIZE_MAX;
		m_vShown.clear();
		m_vNames.clear();
		m_vUnwindHay.clear();
		m_vSummary.clear();
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptList && !CreateChildren() ) { return false; }
			m_eExceptions.Load( (*m_ppoPeObject) );
			const auto & vEntries = m_eExceptions.Entries();
			BuildNames();
			for ( auto & aUnwind : m_eExceptions.Unwinds() ) {
				std::wstring wsHay;
				AppendLower( wsHay, m_eExceptions.FlagsText( aUnwind.ui8Flags ) );
				for ( auto & aOp : aUnwind.vOperations ) {
					AppendLower( wsHay, aOp.wsName );
					AppendLower( wsHay, aOp.wsText );
				}
				if ( aUnwind.bHandler ) {
					AppendLower( wsHay, CPeFormat::Hex( aUnwind.ui32HandlerRva, 8 ) );
					AppendLower( wsHay, DisplayName( aUnwind.sHandlerName ) );
					AppendLower( wsHay, std::wstring( aUnwind.sHandlerName.begin(), aUnwind.sHandlerName.end() ) );
				}
				m_vUnwindHay.push_back( std::move( wsHay ) );
			}
			if ( m_eExceptions.Present() ) {
				uint64_t ui64Off = 0;
				const bool bFile = m_eExceptions.DirectoryOffset( ui64Off );
				m_vSummary.push_back( { _DEC_WS_C72EEBE5_Directory_RVA_, CPeFormat::Hex( m_eExceptions.DirectoryRva(), 8 ) } );
				m_vSummary.push_back( { _DEC_WS_A4A30FDE_File_offset_, bFile ? CPeFormat::Hex( ui64Off, 8 ) : CPeFormat::Dash() } );
				m_vSummary.push_back( { _DEC_WS_785F5159_Size_, CPeFormat::Dec( m_eExceptions.DirectorySize() ) + _DEC_WS_5A7CA795__bytes__ + CPeFormat::Hex( m_eExceptions.DirectorySize(), 1 ) + _DEC_WS_90B077E1__ } );
				m_vSummary.push_back( { _DEC_WS_065B9AE5_Entries_, CPeFormat::Dec( vEntries.size() ) } );
				const std::wstring wsSect = m_eExceptions.SectionName( m_eExceptions.DirectorySection() );
				m_vSummary.push_back( { _DEC_WS_DDE0D8FA_Section_, wsSect.size() ? CSecureWString( wsSect ) : CPeFormat::Dash() } );
			}
			for ( size_t I = 0; I < vEntries.size() && m_sSelEntry == SIZE_MAX; ++I ) { m_sSelEntry = I; }
			ApplyFilter();
			UpdateInspector();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Called when symbols are loaded or released for any image.
	 *
	 * \param _wsImagePath The image.
	 **/
	void CPeExceptionsPage::SymbolsChanged( const std::wstring &_wsImagePath ) {
		if ( !m_ppoPeObject || !m_ptList || CSymbolManager::Key( _wsImagePath ) != CSymbolManager::Key( m_ppoPeObject->GetPath() ) ) { return; }
		try {
			BuildNames();
			ApplyFilter();
			UpdateInspector();
		}
		catch ( ... ) {}
		Layout();
	}

	/**
	 * Builds the display names of the entries from exports and, when they are loaded, debugging symbols.
	 **/
	void CPeExceptionsPage::BuildNames() {
		const auto & vEntries = m_eExceptions.Entries();
		m_vNames.clear();
		m_vNames.reserve( vEntries.size() );
		auto pssSymbols = m_ppoPeObject ? CSymbolManager::Instance().Find( m_ppoPeObject->GetPath() ) : nullptr;
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			CSecureWString swsName = DisplayName( vEntries[I].sSymbol );
			if ( swsName.empty() && pssSymbols ) {
				uint32_t ui32Disp = 0;
				const CPdbFile::MX_SYMBOL * psSym = pssSymbols->Find( vEntries[I].ui32Begin, ui32Disp, true );
				if ( psSym && psSym->bCode ) {
					swsName = DisplayName( psSym->sName );
					if ( ui32Disp ) { swsName += _DEC_WS_7EBE16CD__ + CPeFormat::Hex( ui32Disp, 1 ); }
				}
			}
			m_vNames.push_back( swsName );
		}
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			const auto & eEntry = vEntries[I];
			if ( m_vNames[I].empty() && eEntry.sPrimary != I && eEntry.sPrimary < vEntries.size() && m_vNames[eEntry.sPrimary].size() ) {
				m_vNames[I] = m_vNames[eEntry.sPrimary] + _DEC_WS_244996A8___fragment_;
			}
		}
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selected entry.
	 **/
	CSecureWString CPeExceptionsPage::StatusText() const {
		if ( m_sSelEntry >= m_eExceptions.Entries().size() ) { return CSecureWString(); }
		const auto & eEntry = m_eExceptions.Entries()[m_sSelEntry];
		CSecureWString swsRet = _DEC_WS_BEEE9AD2_Entry_ + IndexText( m_sSelEntry ) + CPeFormat::Dot() + CPeFormat::Hex( eEntry.ui32Begin, 8 );
		if ( m_vNames[m_sSelEntry].size() ) { swsRet += CPeFormat::Dot() + m_vNames[m_sSelEntry]; }
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary and the shown entries.
	 **/
	CSecureWString CPeExceptionsPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_213551C2_Exception_Table + CPeFormat::Dot() + CSecureWString( m_eExceptions.ArchName() ) + CPeFormat::Dot() + CSecureWString( m_eExceptions.FormatName() );
		AppendCrLf( swsRet );
		for ( auto & aPart : m_vSummary ) {
			swsRet += aPart.first + _DEC_WS_E96CCF45__ + aPart.second;
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		const CSecureWString swsTitles[8] = { _DEC_WS_70659EFF__, _DEC_WS_EBBEAA11_Begin_RVA, _DEC_WS_F723E433_End_RVA, _DEC_WS_57F28B54_Size, _DEC_WS_ECD18F60_Unwind_RVA, _DEC_WS_CAC46EBE_Flags, _DEC_WS_3D5BF535_Function___Symbol, _DEC_WS_7CAC602A_Status };
		for ( size_t I = 0; I < 8; ++I ) {
			if ( I ) { swsRet.push_back( L'\t' ); }
			swsRet += swsTitles[I];
		}
		AppendCrLf( swsRet );
		for ( size_t sIdx : m_vShown ) {
			const std::vector<CSecureWString> vCells = EntryCells( sIdx );
			for ( size_t I = 0; I < vCells.size(); ++I ) {
				if ( I ) { swsRet.push_back( L'\t' ); }
				swsRet += vCells[I];
			}
			AppendCrLf( swsRet );
		}
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeExceptionsPage::CreateChildren() {
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		if ( !plmLayout ) { return false; }
		auto fNative = [&]( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx ) -> CWidget * {
			LSW_WIDGET_LAYOUT wlLayout = {};
			wlLayout.ltType = _wType;
			wlLayout.wId = _wId;
			wlLayout.bEnabled = TRUE;
			wlLayout.dwWidth = 10;
			wlLayout.dwHeight = 10;
			wlLayout.dwStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | _dwStyle;
			wlLayout.dwStyleEx = _dwStyleEx;
			CWidget * pwRet = plmLayout->CreateWidget( plmLayout->FixLayout( wlLayout ), this, TRUE, NULL, 0 );
			if ( pwRet && pwRet->Wnd() ) { ::SendMessageW( pwRet->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_NORMAL )), FALSE ); }
			return pwRet;
		};
		auto fItems = [&]( CWidget * _pwCombo, std::initializer_list<CSecureWString> _ilItems, uint32_t _ui32Sel ) {
			for ( const auto & aItem : _ilItems ) { ::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
			::SendMessageW( _pwCombo->Wnd(), CB_SETCURSEL, _ui32Sel, 0 );
		};

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwKind = fNative( LSW_LT_COMBOBOX, MX_CI_KIND, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwFindEdit = fNative( LSW_LT_EDIT, MX_CI_FIND_EDIT, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwFind = fNative( LSW_LT_BUTTON, MX_CI_FIND, BS_PUSHBUTTON, 0 );
		if ( !m_pwFilter || !m_pwKind || !m_pwAddresses || !m_pwFindEdit || !m_pwFind ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_A564433F_Filter_functions__addresses__flags__unwind_operations + CSecureWString( 1, wchar_t( 0x2026 ) );
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
			const CSecureWString swsFindCue = _DEC_WS_8D05DBE1_0x00001560;
			::SendMessageW( m_pwFindEdit->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsFindCue.c_str()) );
			::SendMessageW( m_pwFindEdit->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_MONO )), FALSE );
			::SendMessageW( m_pwFindEdit->Wnd(), EM_SETLIMITTEXT, 40, 0 );
		}
		::SetWindowTextW( m_pwFind->Wnd(), _DEC_WS_699CCB3A_Find.c_str() );
		fItems( m_pwKind, { _DEC_WS_442FEF60_All_entries, _DEC_WS_17AEB9F5_No_handler, _DEC_WS_62AE59D1_Exception_handler, _DEC_WS_01E21F94_Termination_handler, _DEC_WS_1F99934D_Chained_unwind }, m_ui32Kind );
		fItems( m_pwAddresses, { _DEC_WS_7D43A818_RVA, _DEC_WS_6CA0D601_Preferred_VA, _DEC_WS_7A0DC64C_File_Offset }, m_ui32AddressMode );

		m_ptList = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_LIST, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptList ) { return false; }
		m_ptList->SetSortable( true );
		m_ptList->SetMultiSelect( true );
		m_ptList->SetEmptyText( _DEC_WS_BED070AB_No_runtime_function_entries_match_ );
		m_ptList->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptList->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( !m_fOnAction || size_t( _ui32Id ) >= m_eExceptions.Entries().size() ) { return; }
			const auto & eEntry = m_eExceptions.Entries()[_ui32Id];
			if ( eEntry.bRecordFile ) { m_fOnAction( MX_A_RECORD_IN_HEX, eEntry.ui64RecordOffset, m_eExceptions.RecordSize() ); }
		} );
		m_ptList->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ListMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );

		const CSecureWString swsButtons[5] = { _DEC_WS_EBD68EFE_Record_in_Hex, _DEC_WS_BEF25AC3_Unwind_in_Hex, _DEC_WS_82E06706_Disassemble, _DEC_WS_080ECD8C_Disassemble_Handler, _DEC_WS_0B24283C_Go_to_Primary_Entry };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_RECORD_IN_HEX + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_31E94496_Function_Details, _DEC_WS_6680394E_Unwind_Codes, _DEC_WS_DEA99585_Handler___Chain, _DEC_WS_3EF5AD3F_Raw_Bytes, _DEC_WS_59F158BE_Validation } );
		m_ptsTabs->SetSelected( MX_IT_CODES, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_pedDiagram = new( std::nothrow ) CPeExceptionDiagram( ChildLayout( MX_CI_DIAGRAM ), this );
		m_ptCodes = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CODES, WS_TABSTOP | WS_VSCROLL ), this );
		m_ptChecks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CHECKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ppgLeft || !m_ppgRight || !m_pedDiagram || !m_ptCodes || !m_ptChecks ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 5 );
			const CSecureWString swsTitles[5] = { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_E04F1651_Opcode, _DEC_WS_6BBB9E69_Info, _DEC_WS_09B51AD4_Slots, _DEC_WS_9B7024CE_Operation };
			const int iWidths[5] = { 64, 170, 60, 48, 200 };
			for ( size_t I = 0; I < 5; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
				vColumns[I].bMono = I < 3;
			}
			vColumns[3].bRight = true;
			vColumns[4].bStretch = true;
			m_ptCodes->SetColumns( vColumns );
			m_ptCodes->SetSortable( false );
			m_ptCodes->SetEmptyText( _DEC_WS_96F40EF3_No_unwind_operations_ );
		}
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 3 );
			vColumns[0].swsTitle = _DEC_WS_FD4F8317_Check;
			vColumns[0].iWidth = 190;
			vColumns[1].swsTitle = _DEC_WS_14C6C425_Result;
			vColumns[1].iWidth = 100;
			vColumns[2].swsTitle = _DEC_WS_BD9B3216_Details;
			vColumns[2].iWidth = 320;
			vColumns[2].bStretch = true;
			m_ptChecks->SetColumns( vColumns );
			m_ptChecks->SetSortable( false );
			m_ptChecks->SetEmptyText( _DEC_WS_7F98D2B8_Nothing_to_check_ );
		}
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeExceptionsPage::Layout() {
		if ( !m_ptList || !m_pwFilter || !m_pwKind || !m_pwAddresses || !m_pwFindEdit || !m_pwFind || !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_pedDiagram || !m_ptCodes || !m_ptChecks ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();
		const bool bDecoded = m_eExceptions.Present() && m_eExceptions.RecordSize() != 0;

		HDWP hDwp = ::BeginDeferWindowPos( 24 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		auto fShow = [&]( CWidget * _pwControl, bool _bShow ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const bool bVisible = (::GetWindowLongW( _pwControl->Wnd(), GWL_STYLE ) & WS_VISIBLE) != 0;
			if ( bVisible != _bShow ) { ::ShowWindow( _pwControl->Wnd(), _bShow ? SW_SHOW : SW_HIDE ); }
		};
		int iLabelW[3] = {};
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iLabelW[0] = TextWidth( hDc, _DEC_WS_2AFBB7F7_Kind_.c_str(), MX_F_NORMAL );
				iLabelW[1] = TextWidth( hDc, _DEC_WS_AFE84ACB_Addresses_.c_str(), MX_F_NORMAL );
				iLabelW[2] = TextWidth( hDc, _DEC_WS_1426D175_Find_address_.c_str(), MX_F_NORMAL );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 200 );

		CWidget * pwAll[] = { m_pwFilter, m_pwKind, m_pwAddresses, m_pwFindEdit, m_pwFind, m_ptList, m_pwButtons[0], m_pwButtons[1], m_pwButtons[2], m_pwButtons[3], m_pwButtons[4], m_ptsTabs };
		for ( auto aControl : pwAll ) { fShow( aControl, bDecoded ); }
		if ( !bDecoded ) {
			fShow( m_ppgLeft, false );
			fShow( m_ppgRight, false );
			fShow( m_pedDiagram, false );
			fShow( m_ptCodes, false );
			fShow( m_ptChecks, false );
			m_rToolbarCard = m_rListCard = m_rInspectorCard = LSW_RECT();
			m_rMessageCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iPad * 2 + FontHeight( MX_F_BOLD ) + Scale( 6 ) + FontHeight( MX_F_NORMAL ) * 4 );
			iY = m_rMessageCard.bottom + iMargin;
			if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
			if ( iY != m_iContentH ) { SetContentHeight( iY ); }
			::InvalidateRect( Wnd(), NULL, FALSE );
			return;
		}
		m_rMessageCard = LSW_RECT();

		{
			const int iRow1 = iY + iPad;
			const int iRight = iMargin + iWidth - iPad;
			const int iKindW = Scale( 160 ), iAddrW = Scale( 124 );
			int iX = iRight - iAddrW;
			fPlace( m_pwAddresses, iX, iRow1, iAddrW, iDrop );
			iX -= Scale( 8 ) + iLabelW[1];
			m_ptLabels[1] = { iX, iRow1 };
			iX -= Scale( 16 ) + iKindW;
			fPlace( m_pwKind, iX, iRow1, iKindW, iDrop );
			iX -= Scale( 8 ) + iLabelW[0];
			m_ptLabels[0] = { iX, iRow1 };
			fPlace( m_pwFilter, iMargin + iPad, iRow1, std::max( iX - Scale( 16 ) - (iMargin + iPad), Scale( 100 ) ), m_iCtrlH );
			const int iRow2 = iRow1 + m_iCtrlH + Scale( 10 );
			m_ptLabels[2] = { iMargin + iPad, iRow2 };
			const int iEditX = iMargin + iPad + iLabelW[2] + Scale( 8 );
			const int iEditW = Scale( 170 );
			fPlace( m_pwFindEdit, iEditX, iRow2, iEditW, m_iCtrlH );
			const int iFindW = ButtonWidth( m_pwFind );
			fPlace( m_pwFind, iEditX + iEditW + Scale( 8 ), iRow2 + (m_iCtrlH - iButtonH) / 2, iFindW, iButtonH );
			m_iFindResultX = iEditX + iEditW + Scale( 8 ) + iFindW + Scale( 12 );
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow2 + std::max( m_iCtrlH, iButtonH ) + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}

		{
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			const int iListH = CPeTable::HeightForRows( std::clamp<size_t>( m_vShown.size(), 6, 16 ) );
			fPlace( m_ptList, iMargin + 1, iY + 1, iWidth - 2, iListH );
			m_iListFootY = iY + 1 + iListH;
			m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iListFootY + iFootH );
			iY = m_rListCard.bottom + iGap;
		}

		{
			const int iInner = iWidth - iPad * 2;
			m_iInspectorHeadY = iY + iPad;
			const int iButtonsY = m_iInspectorHeadY + FontHeight( MX_F_BOLD ) + Scale( 10 );
			int iX = iMargin + iPad;
			int iRowY = iButtonsY;
			for ( auto aButton : m_pwButtons ) {
				const int iW = ButtonWidth( aButton );
				if ( iX + iW > iMargin + iWidth - iPad && iX > iMargin + iPad ) {
					iX = iMargin + iPad;
					iRowY += iButtonH + Scale( 6 );
				}
				fPlace( aButton, iX, iRowY, iW, iButtonH );
				iX += iW + Scale( 8 );
			}
			const int iTabsTop = iRowY + iButtonH + Scale( 12 );
			fPlace( m_ptsTabs, iMargin + iPad, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
			m_iContentTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
			const size_t sTab = m_ptsTabs->Selected();
			fShow( m_ppgLeft, sTab == MX_IT_DETAILS || sTab == MX_IT_HANDLER );
			fShow( m_ppgRight, sTab == MX_IT_DETAILS );
			fShow( m_ptCodes, sTab == MX_IT_CODES );
			fShow( m_pedDiagram, sTab == MX_IT_CODES || sTab == MX_IT_RAW );
			fShow( m_ptChecks, sTab == MX_IT_VALIDATION );
			int iBottom = m_iContentTop;
			const int iColGap = Scale( 24 );
			if ( sTab == MX_IT_DETAILS ) {
				const bool bTwo = iInner >= Scale( 600 );
				const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iMargin + iPad, m_iContentTop, iColW, iLeftH );
				const int iRightX = bTwo ? iMargin + iPad + iColW + iColGap : iMargin + iPad;
				const int iRightY = bTwo ? m_iContentTop : m_iContentTop + iLeftH + Scale( 14 );
				const int iRightH = std::max( m_ppgRight->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgRight, iRightX, iRightY, iColW, iRightH );
				iBottom = std::max( m_iContentTop + iLeftH, iRightY + iRightH );
			}
			else if ( sTab == MX_IT_CODES ) {
				const int iHeadH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
				const int iTop = m_iContentTop + iHeadH;
				const bool bTwo = iInner >= Scale( 700 );
				const int iStackW = bTwo ? std::clamp( iInner * 2 / 5, Scale( 240 ), Scale( 360 ) ) : iInner;
				const int iTableW = bTwo ? iInner - iStackW - iColGap : iInner;
				const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptCodes->RowCount(), 3, 16 ) );
				fPlace( m_ptCodes, iMargin + iPad, iTop + iTitleH, iTableW, iTableH );
				m_iCodesNoteY = iTop + iTitleH + iTableH + Scale( 6 );
				const int iLeftBottom = m_iCodesNoteY + (m_swsCodesNote.size() ? FontHeight( MX_F_SMALL ) * 2 + Scale( 4 ) : 0);
				const int iStackX = bTwo ? iMargin + iPad + iTableW + iColGap : iMargin + iPad;
				const int iStackY = bTwo ? iTop : iLeftBottom + Scale( 14 );
				m_ptStackTitle = { iStackX, iStackY };
				const int iDiagH = m_pedDiagram->PreferredHeight( iStackW );
				fPlace( m_pedDiagram, iStackX, iStackY + iTitleH, iStackW, iDiagH );
				m_iStackNoteY = iStackY + iTitleH + iDiagH + Scale( 6 );
				const int iRightBottom = m_iStackNoteY + (m_swsStackNote.size() ? FontHeight( MX_F_SMALL ) * 2 + Scale( 4 ) : 0);
				iBottom = std::max( iLeftBottom, iRightBottom );
			}
			else if ( sTab == MX_IT_HANDLER ) {
				const int iH = std::max( m_ppgLeft->PreferredHeight( std::min( iInner, Scale( 760 ) ) ), Scale( 24 ) );
				fPlace( m_ppgLeft, iMargin + iPad, m_iContentTop, std::min( iInner, Scale( 760 ) ), iH );
				iBottom = m_iContentTop + iH;
			}
			else if ( sTab == MX_IT_RAW ) {
				const int iW = std::min( iInner, Scale( 900 ) );
				const int iH = m_pedDiagram->PreferredHeight( iW );
				fPlace( m_pedDiagram, iMargin + iPad, m_iContentTop, iW, iH );
				iBottom = m_iContentTop + iH;
			}
			else {
				const int iH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptChecks->RowCount(), 3, 18 ) );
				fPlace( m_ptChecks, iMargin + iPad, m_iContentTop, iInner, iH );
				iBottom = m_iContentTop + iH;
			}
			m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iBottom + iPad );
			iY = m_rInspectorCard.bottom + iMargin;
		}

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Applies the filters and fills the list.
	 **/
	void CPeExceptionsPage::ApplyFilter() {
		const auto & vEntries = m_eExceptions.Entries();
		m_vShown.clear();
		std::set<size_t> sUnwinds;
		bool bSelShown = false;
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			if ( !Matches( I ) ) { continue; }
			m_vShown.push_back( I );
			if ( vEntries[I].sUnwind != SIZE_MAX ) { sUnwinds.insert( vEntries[I].sUnwind ); }
			if ( I == m_sSelEntry ) { bSelShown = true; }
		}
		m_sShownUnwinds = sUnwinds.size();
		if ( !bSelShown ) { m_sSelEntry = m_vShown.size() ? m_vShown[0] : SIZE_MAX; }
		FillList();
	}

	/**
	 * Fills the list from m_vShown.
	 **/
	void CPeExceptionsPage::FillList() {
		if ( !m_ptList ) { return; }
		const MX_COLORS & cColors = Colors();
		if ( m_ui32ColumnsMode != m_ui32AddressMode ) {
			m_ui32ColumnsMode = m_ui32AddressMode;
			const size_t sSortCol = m_ptList->SortColumn();
			const bool bDesc = m_ptList->SortDescending();
			CSecureWString swsSuffix = _DEC_WS_03740128__RVA;
			if ( m_ui32AddressMode == MX_AM_PREFERRED_VA ) { swsSuffix = _DEC_WS_2A361426__VA; }
			else if ( m_ui32AddressMode == MX_AM_FILE_OFFSET ) { swsSuffix = _DEC_WS_BDB588A7__Offset; }
			const bool bWide = m_ui32AddressMode == MX_AM_PREFERRED_VA && m_eExceptions.Is64();
			std::vector<CPeTable::MX_COLUMN> vColumns( 8 );
			const CSecureWString swsTitles[8] = { _DEC_WS_70659EFF__, _DEC_WS_BB44BA11_Begin + swsSuffix, _DEC_WS_38B17551_End + swsSuffix, _DEC_WS_57F28B54_Size, _DEC_WS_CBCC7A29_Unwind + swsSuffix, _DEC_WS_CAC46EBE_Flags, _DEC_WS_3D5BF535_Function___Symbol, _DEC_WS_7CAC602A_Status };
			const int iWidths[8] = { 44, bWide ? 150 : 96, bWide ? 150 : 96, 64, bWide ? 150 : 96, 92, 220, 96 };
			for ( size_t I = 0; I < 8; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
				vColumns[I].bMono = I < 5;
			}
			vColumns[6].bStretch = true;
			vColumns[6].bTextSort = true;
			vColumns[5].bTextSort = true;
			m_ptList->SetColumns( vColumns );
			if ( sSortCol < 8 ) { m_ptList->SetSort( sSortCol, bDesc ); }
		}
		const auto & vEntries = m_eExceptions.Entries();
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sIdx : m_vShown ) {
			const auto & eEntry = vEntries[sIdx];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sIdx );
			rRow.vCells = EntryCells( sIdx );
			const uint32_t ui32Severity = eEntry.ui32Status == X::MX_S_OK ? 0 : (eEntry.ui32Status == X::MX_S_WARNING ? 1 : (eEntry.ui32Status == X::MX_S_UNSUPPORTED ? 2 : 3));
			rRow.vSortKeys = { sIdx, eEntry.ui32Begin, eEntry.ui32End, uint64_t( eEntry.ui32End ) - eEntry.ui32Begin, eEntry.bPacked ? ~0ULL : eEntry.ui32UnwindRva, eEntry.ui8Flags, 0, ui32Severity };
			COLORREF crFlags = cColors.crSubtle;
			if ( eEntry.ui8Flags & X::MX_UF_CHAININFO ) { crFlags = cColors.crAccent; }
			else if ( eEntry.ui8Flags & X::MX_UF_EHANDLER ) { crFlags = cColors.crWarning; }
			else if ( eEntry.ui8Flags & X::MX_UF_UHANDLER ) { crFlags = RGB( 0x9B, 0x7B, 0xE0 ); }
			rRow.vColors = { cColors.crSubtle, CLR_INVALID, CLR_INVALID, CLR_INVALID, eEntry.bPacked ? cColors.crSubtle : CLR_INVALID, crFlags, m_vNames[sIdx].empty() ? cColors.crSubtle : CLR_INVALID, StatusColor( eEntry.ui32Status ) };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptList->SetRows( vRows );
		if ( m_sSelEntry != SIZE_MAX ) { m_ptList->SetSelectedId( uint32_t( m_sSelEntry ), false ); }
	}

	/**
	 * Fills the inspector for the selected entry.
	 **/
	void CPeExceptionsPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_pedDiagram || !m_ptCodes || !m_ptChecks ) { return; }
		const MX_COLORS & cColors = Colors();
		const auto & vEntries = m_eExceptions.Entries();
		const auto & vUnwinds = m_eExceptions.Unwinds();
		const size_t sTab = m_ptsTabs->Selected();
		UpdateButtons();
		m_swsCodesNote.clear();
		m_swsStackNote.clear();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fNoteText = []( const std::vector<std::wstring> &_vLines ) {
			CSecureWString swsRet;
			for ( auto & aLine : _vLines ) {
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += CSecureWString( aLine );
			}
			return swsRet;
		};
		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight;

		if ( sTab == MX_IT_VALIDATION ) {
			std::vector<CPeTable::MX_ROW> vRows;
			for ( uint32_t I = 0; I < X::MX_C_TOTAL; ++I ) {
				const X::MX_CHECK & cCheck = m_eExceptions.Check( I );
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				CSecureWString swsResult;
				COLORREF crResult = cColors.crSubtle;
				switch ( cCheck.ui32Result ) {
					case X::MX_R_PASS : { swsResult = CSecureWString( 1, wchar_t( 0x2713 ) ) + _DEC_WS_48E57C1F__Pass; crResult = cColors.crGood; break; }
					case X::MX_R_INFO : { swsResult = _DEC_WS_6F8F552A_Note; break; }
					case X::MX_R_WARNING : { swsResult = CSecureWString( 1, wchar_t( 0x26A0 ) ) + _DEC_WS_8ECBC71B__Warning; crResult = cColors.crWarning; break; }
					case X::MX_R_FAIL : { swsResult = CSecureWString( 1, wchar_t( 0x2715 ) ) + _DEC_WS_00B28372__Fail; crResult = cColors.crBad; break; }
					default : { swsResult = _DEC_WS_303A9740_Not_applicable; }
				}
				rRow.vCells = { CSecureWString( X::CheckName( I ) ), swsResult, CSecureWString( cCheck.wsDetails ) };
				rRow.vColors = { CLR_INVALID, crResult, CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptChecks->SetRows( vRows );
			return;
		}

		const bool bSel = m_sSelEntry < vEntries.size();
		const X::MX_ENTRY * peEntry = bSel ? &vEntries[m_sSelEntry] : nullptr;
		const X::MX_UNWIND * puUnwind = (peEntry && peEntry->sUnwind < vUnwinds.size()) ? &vUnwinds[peEntry->sUnwind] : nullptr;
		const bool bAmd64 = m_eExceptions.Arch() == X::MX_A_AMD64;

		if ( sTab == MX_IT_DETAILS && peEntry ) {
			CPePropertyGrid::MX_GROUP gRecord;
			gRecord.swsTitle = CSecureWString( m_eExceptions.FormatName() );
			fProp( gRecord, _DEC_WS_636DC2CF_Record_RVA, CPeFormat::Hex( peEntry->ui32RecordRva, 8 ), true );
			fProp( gRecord, _DEC_WS_BB65E747_Record_File_Offset, peEntry->bRecordFile ? CPeFormat::Hex( peEntry->ui64RecordOffset, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, peEntry->bRecordFile );
			fProp( gRecord, _DEC_WS_DF0BC666_BeginAddress, CPeFormat::Hex( peEntry->ui32Begin, 8 ) + (m_eExceptions.Arch() == X::MX_A_ARM ? _DEC_WS_450EF1CD___Thumb_bit_cleared_ : CSecureWString()), true );
			fProp( gRecord, _DEC_WS_0486D986_EndAddress, CPeFormat::Hex( peEntry->ui32End, 8 ) + (bAmd64 ? _DEC_WS_988BF1BD___exclusive_ : _DEC_WS_E09F32B0___from_FunctionLength__exclusive_), true );
			fProp( gRecord, _DEC_WS_06D19B84_Length, CPeFormat::Dec( uint64_t( peEntry->ui32End ) - peEntry->ui32Begin ) + _DEC_WS_5A7CA795__bytes__ + CPeFormat::Hex( uint64_t( peEntry->ui32End ) - peEntry->ui32Begin, 1 ) + _DEC_WS_90B077E1__, false );
			CSecureWString swsUnwind = CPeFormat::Hex( peEntry->ui32UnwindField, 8 );
			if ( peEntry->bPacked ) { swsUnwind += _DEC_WS_5041DD12___packed_unwind_data_; }
			else if ( peEntry->bIndirect ) { swsUnwind += _DEC_WS_22538D3C___indirect__RUNTIME_FUNCTION_at_ + CPeFormat::Hex( peEntry->ui32UnwindField & ~1U, 8 ) + _DEC_WS_90B077E1__; }
			fProp( gRecord, _DEC_WS_E264D215_UnwindData, swsUnwind, true );
			const std::wstring wsSect = m_eExceptions.SectionName( peEntry->sSection );
			fProp( gRecord, _DEC_WS_B7285F2B_Code_Section, wsSect.size() ? CSecureWString( wsSect ) + (m_eExceptions.SectionIsCode( peEntry->sSection ) ? CSecureWString() : _DEC_WS_18FEF497___not_executable_) : CSecureWString(), false );
			fProp( gRecord, _DEC_WS_3D5BF535_Function___Symbol, m_vNames[m_sSelEntry], false );
			fProp( gRecord, _DEC_WS_7CAC602A_Status, StatusLabel( peEntry->ui32Status ), false );
			const std::vector<std::wstring> vProblems = X::ProblemTexts( peEntry->ui32Problems );
			if ( vProblems.size() ) {
				gRecord.swsNote = fNoteText( vProblems );
				gRecord.crNote = peEntry->ui32Status == X::MX_S_INVALID ? cColors.crBad : cColors.crWarning;
			}
			vLeft.push_back( gRecord );
			if ( peEntry->bPacked ) {
				CPePropertyGrid::MX_GROUP gPacked;
				gPacked.swsTitle = _DEC_WS_4B978915_Packed_unwind_data;
				for ( auto & aRow : peEntry->vPacked ) { fProp( gPacked, CSecureWString( aRow.first ), CSecureWString( aRow.second ), false ); }
				vRight.push_back( gPacked );
			}
			else if ( puUnwind ) {
				CPePropertyGrid::MX_GROUP gUnwind;
				gUnwind.swsTitle = bAmd64 ? _DEC_WS_241A1F5B_UNWIND_INFO : _DEC_WS_AF065804_Unwind_information___xdata_;
				fProp( gUnwind, _DEC_WS_7D43A818_RVA, CPeFormat::Hex( puUnwind->ui32Rva, 8 ), true );
				fProp( gUnwind, _DEC_WS_7A0DC64C_File_Offset, puUnwind->bFile ? CPeFormat::Hex( puUnwind->ui64Offset, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, puUnwind->bFile );
				if ( !puUnwind->bReadable ) { fProp( gUnwind, _DEC_WS_4D8C7321_Contents, _DEC_WS_B840A1B7_Not_readable, false ); }
				else if ( bAmd64 ) {
					fProp( gUnwind, _DEC_WS_70A1EA5F_Version, CPeFormat::Dec( puUnwind->ui8Version ), false );
					const std::wstring wsFlags = m_eExceptions.FlagsText( puUnwind->ui8Flags );
					fProp( gUnwind, _DEC_WS_CAC46EBE_Flags, (wsFlags.size() ? CSecureWString( wsFlags ) : _DEC_WS_DFA2AFF1_None) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( puUnwind->ui8Flags, 2 ) + _DEC_WS_90B077E1__, false );
					fProp( gUnwind, _DEC_WS_684A73D0_SizeOfProlog, CPeFormat::Dec( puUnwind->ui8SizeOfProlog ) + _DEC_WS_C1D51046__bytes, false );
					fProp( gUnwind, _DEC_WS_DD7FBA92_CountOfCodes, CPeFormat::Dec( puUnwind->ui8CountOfCodes ) + _DEC_WS_B8386658__slots + CPeFormat::Dot() + CPeFormat::Dec( puUnwind->vOperations.size() ) +
						(puUnwind->vOperations.size() == 1 ? _DEC_WS_535FD965__operation : _DEC_WS_26850505__operations), false );
					fProp( gUnwind, _DEC_WS_BA77E867_FrameRegister, puUnwind->ui8FrameRegister ? (CSecureWString( X::Amd64Register( puUnwind->ui8FrameRegister ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( puUnwind->ui8FrameRegister ) + _DEC_WS_90B077E1__) : _DEC_WS_DFA2AFF1_None, false );
					fProp( gUnwind, _DEC_WS_91DA1A6F_FrameOffset, CPeFormat::Dec( puUnwind->ui8FrameOffset ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( uint32_t( puUnwind->ui8FrameOffset ) * 16, 2 ) + _DEC_WS_0FCE4654__bytes_, false );
				}
				else {
					fProp( gUnwind, _DEC_WS_AD7DE8AD_FunctionLength, CPeFormat::Dec( puUnwind->ui32FunctionLength ) + _DEC_WS_C1D51046__bytes, false );
					fProp( gUnwind, _DEC_WS_70A1EA5F_Version, CPeFormat::Dec( puUnwind->ui8Version ), false );
					fProp( gUnwind, _DEC_WS_EA82F262_X__Exception_Data_, (puUnwind->ui8Flags & X::MX_UF_EHANDLER) ? _DEC_WS_D50100AE_1__handler_follows_ : _DEC_WS_F4DBDF21_0, false );
					fProp( gUnwind, _DEC_WS_F4520820_E__Packed_Epilog_, puUnwind->bE ? _DEC_WS_487B8602_1__one_epilog__codes_at_index_ + CPeFormat::Dec( puUnwind->ui32EpilogCount ) + _DEC_WS_90B077E1__ : _DEC_WS_F4DBDF21_0, false );
					if ( m_eExceptions.Arch() == X::MX_A_ARM ) { fProp( gUnwind, _DEC_WS_23A2FA26_F__Fragment_, puUnwind->bF ? _DEC_WS_AFE2E275_1__no_prolog_ : _DEC_WS_F4DBDF21_0, false ); }
					fProp( gUnwind, _DEC_WS_4F2D3063_Epilog_Scopes, puUnwind->bE ? _DEC_WS_B51FAC3D_Packed_in_the_header : CPeFormat::Dec( puUnwind->ui32EpilogCount ), false );
					fProp( gUnwind, _DEC_WS_2924C942_Code_Bytes, CPeFormat::Dec( puUnwind->ui32CodeBytes ) + CPeFormat::Dot() + CPeFormat::Dec( puUnwind->vOperations.size() ) + _DEC_WS_01EC86BB__operations_decoded, false );
				}
				fProp( gUnwind, _DEC_WS_D0432E4C_References, CPeFormat::Dec( puUnwind->sReferences ) + (puUnwind->sReferences == 1 ? _DEC_WS_5B6DCEF8__entry : _DEC_WS_2CC0D184__entries), false );
				vRight.push_back( gUnwind );
			}
		}

		if ( sTab == MX_IT_CODES ) {
			std::vector<CPeTable::MX_ROW> vRows;
			CPeExceptionDiagram::MX_DATA dStack;
			uint32_t ui32RowId = 0;
			auto fRow = [&]( const std::vector<CSecureWString> &_vCells, const std::vector<COLORREF> &_vColors ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = ui32RowId++;
				rRow.vCells = _vCells;
				rRow.vColors = _vColors;
				vRows.push_back( std::move( rRow ) );
			};
			if ( peEntry && peEntry->bPacked ) {
				for ( auto & aOp : peEntry->vDerived ) {
					fRow( { CSecureWString(), aOp.ui32Phase ? _DEC_WS_2679D6DB_epilog : _DEC_WS_2AC9494F_prolog, CSecureWString(), CSecureWString(), CSecureWString( aOp.wsText ) }, { CLR_INVALID, cColors.crSubtle } );
				}
				m_swsCodesNote = _DEC_WS_515F1E29_Derived_from_the_packed_unwind_data__the_prolog_is_listed_last_instruction_first_;
				dStack.swsMessage = _DEC_WS_37F7AB73_A_stack_layout_is_drawn_for_AMD64_unwind_information___See_the_packed_fields_on_the_Function_Details_tab_;
			}
			else if ( puUnwind ) {
				uint32_t ui32LastPhase = 0;
				for ( auto & aOp : puUnwind->vOperations ) {
					if ( !bAmd64 && aOp.ui32Phase != ui32LastPhase ) {
						ui32LastPhase = aOp.ui32Phase;
						CSecureWString swsWhere;
						if ( puUnwind->bE ) { swsWhere = _DEC_WS_78D6E730_packed_epilog__codes_at_index_ + CPeFormat::Dec( puUnwind->ui32EpilogCount ); }
						else if ( aOp.ui32Phase - 1 < puUnwind->vEpilogs.size() ) {
							const auto & aEp = puUnwind->vEpilogs[aOp.ui32Phase-1];
							swsWhere = _DEC_WS_C81E5214_at__ + CPeFormat::Hex( aEp.ui32StartOffset, 2 ) + _DEC_WS_39D146DA___codes_at_index_ + CPeFormat::Dec( aEp.ui32StartIndex );
						}
						fRow( { CSecureWString(), _DEC_WS_37F68453_Epilog_ + CPeFormat::Dec( aOp.ui32Phase ), CSecureWString(), CSecureWString(), swsWhere }, { CLR_INVALID, cColors.crAccent, CLR_INVALID, CLR_INVALID, cColors.crSubtle } );
					}
					const COLORREF crBad = aOp.bValid ? CLR_INVALID : cColors.crBad;
					if ( bAmd64 ) {
						fRow( { _DEC_WS_7EBE16CD__ + CPeFormat::Hex( aOp.ui32CodeOffset, 2 ), CSecureWString( aOp.wsName ), CPeFormat::Dec( aOp.ui8Info ), CPeFormat::Dec( aOp.ui32Slots ), CSecureWString( aOp.wsText ) }, { CLR_INVALID, crBad, CLR_INVALID, CLR_INVALID, crBad } );
					}
					else {
						fRow( { _DEC_WS_7EBE16CD__ + CPeFormat::Dec( aOp.ui32Index ), CSecureWString( aOp.wsName ), CSecureWString( aOp.wsBytes ), CPeFormat::Dec( aOp.ui32Slots ), CSecureWString( aOp.wsText ) }, { CLR_INVALID, crBad, cColors.crSubtle, CLR_INVALID, crBad } );
					}
				}
				std::vector<std::wstring> vNotes;
				if ( bAmd64 ) {
					if ( puUnwind->ui8CountOfCodes & 1 ) { vNotes.push_back( _DEC_WS_199B6D61_One_alignment_slot_follows_the_code_array_ ); }
					if ( puUnwind->bChain ) { vNotes.push_back( _DEC_WS_FF62118F_A_chained_RUNTIME_FUNCTION_follows_the_codes_ ); }
					else if ( puUnwind->bHandler ) { vNotes.push_back( _DEC_WS_BEAEE3F3_A_handler_RVA_and_its_data_follow_the_codes_ ); }
					if ( puUnwind->bReadable ) {
						dStack.bValid = true;
						dStack.vStack = puUnwind->vStack;
						dStack.ui32StackSize = puUnwind->ui32StackSize;
						dStack.bFramePointer = puUnwind->bFramePointer;
						dStack.ui32FramePointer = puUnwind->ui32FramePointerOffset;
						dStack.swsFrameRegister = CSecureWString( X::Amd64Register( puUnwind->ui8FrameRegister ) );
						m_swsStackNote = _DEC_WS_88997AC5_Stack_pointer_adjustment__ + CPeFormat::Dec( puUnwind->ui32StackSize ) + _DEC_WS_5A7CA795__bytes__ + CPeFormat::Hex( puUnwind->ui32StackSize, 2 ) +
							_DEC_WS_471E7184_____Offsets_are_relative_to_RSP_at_the_end_of_the_prolog_;
						if ( puUnwind->bChain ) { m_swsStackNote += _DEC_WS_5CF2119E___This_fragment___s_codes_only__the_primary_entry_describes_the_rest_of_the_frame_; }
					}
					else { dStack.swsMessage = _DEC_WS_CDF17954_The_unwind_information_could_not_be_read_; }
				}
				else {
					vNotes.push_back( _DEC_WS_285C6B1E_Codes_are_listed_in_reverse_execution_order__the_last_prolog_instruction_comes_first_ );
					dStack.swsMessage = _DEC_WS_E47E11CB_A_stack_layout_is_drawn_for_AMD64_unwind_information_;
				}
				for ( auto & aNote : vNotes ) {
					if ( m_swsCodesNote.size() ) { m_swsCodesNote += _DEC_WS_EF331695___; }
					m_swsCodesNote += CSecureWString( aNote );
				}
			}
			else { dStack.swsMessage = peEntry ? _DEC_WS_A8FA9C52_The_entry_has_no_readable_unwind_information_ : _DEC_WS_39F12A09_Select_an_entry_; }
			m_ptCodes->SetRows( vRows );
			m_pedDiagram->SetData( CPeExceptionDiagram::MX_M_STACK, dStack );
		}

		if ( sTab == MX_IT_HANDLER && peEntry ) {
			CPePropertyGrid::MX_GROUP gMain;
			const uint8_t ui8Flags = peEntry->ui8Flags;
			const std::wstring wsFlags = m_eExceptions.FlagsText( ui8Flags );
			if ( puUnwind && puUnwind->bChain ) {
				gMain.swsTitle = _DEC_WS_81E4BB30_Chained_unwind_information;
				fProp( gMain, _DEC_WS_CAC46EBE_Flags, CSecureWString( wsFlags ), false );
				fProp( gMain, _DEC_WS_7835F5B8_Chained_Record_RVA, CPeFormat::Hex( puUnwind->ui32ChainRecordRva, 8 ), true );
				fProp( gMain, _DEC_WS_481877CF_Record_BeginAddress, CPeFormat::Hex( puUnwind->ui32ChainBegin, 8 ), true );
				fProp( gMain, _DEC_WS_0DBA79B8_Record_EndAddress, CPeFormat::Hex( puUnwind->ui32ChainEnd, 8 ), true );
				fProp( gMain, _DEC_WS_EB58722B_Record_UnwindData, CPeFormat::Hex( puUnwind->ui32ChainUnwind, 8 ), true );
				const size_t sPrimary = peEntry->sPrimary;
				if ( sPrimary < vEntries.size() && sPrimary != m_sSelEntry ) {
					const auto & ePrimary = vEntries[sPrimary];
					fProp( gMain, _DEC_WS_36FC9F48_Primary_Entry, IndexText( sPrimary ), false );
					fProp( gMain, _DEC_WS_2A826EE3_Primary_Function, DisplayName( ePrimary.sSymbol ), false );
					fProp( gMain, _DEC_WS_08C4FB19_Primary_Begin_RVA, CPeFormat::Hex( ePrimary.ui32Begin, 8 ), true );
					fProp( gMain, _DEC_WS_C10F1DA5_Primary_End_RVA, CPeFormat::Hex( ePrimary.ui32End, 8 ), true );
					fProp( gMain, _DEC_WS_E2E97D03_Primary_Unwind_RVA, CPeFormat::Hex( ePrimary.ui32UnwindRva, 8 ), true );
					fProp( gMain, _DEC_WS_43C4520F_Chain_Depth, CPeFormat::Dec( peEntry->ui32ChainDepth ), false );
				}
				const std::vector<std::wstring> vProblems = X::ProblemTexts( peEntry->ui32Problems & (X::MX_P_CHAIN_BROKEN | X::MX_P_CHAIN_CYCLE | X::MX_P_CHAIN_FRAME) );
				gMain.swsNote = vProblems.size() ? fNoteText( vProblems ) : _DEC_WS_4CED1106_Chained_unwind_information_links_a_noncontiguous_fragment_to_the_function_that_owns_its_frame_;
				gMain.crNote = vProblems.size() ? cColors.crBad : CLR_INVALID;
				vLeft.push_back( gMain );
			}
			else if ( puUnwind && puUnwind->bHandler ) {
				gMain.swsTitle = _DEC_WS_198223BE_Language_specific_handler;
				fProp( gMain, _DEC_WS_CAC46EBE_Flags, CSecureWString( wsFlags ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( ui8Flags, 2 ) + _DEC_WS_90B077E1__, false );
				fProp( gMain, _DEC_WS_4C24079C_Handler_RVA, CPeFormat::Hex( puUnwind->ui32HandlerRva, 8 ), true );
				fProp( gMain, _DEC_WS_952F403F_Handler_File_Offset, FileOffsetText( puUnwind->ui32HandlerRva ), true );
				fProp( gMain, _DEC_WS_E2CE4373_Section, CSecureWString( m_eExceptions.SectionName( m_eExceptions.SectionForRva( puUnwind->ui32HandlerRva ) ) ), false );
				fProp( gMain, _DEC_WS_F711D47F_Handler_Symbol, DisplayName( puUnwind->sHandlerName ), false );
				fProp( gMain, _DEC_WS_294E5E27_Handler_Data_RVA, CPeFormat::Hex( puUnwind->ui32HandlerDataRva, 8 ), true );
				fProp( gMain, _DEC_WS_255469E5_Data_Format, CSecureWString( X::LsdaName( puUnwind->ui32LsdaKind ) ), false );
				if ( puUnwind->ui32Problems & X::MX_P_HANDLER ) {
					gMain.swsNote = _DEC_WS_F6627B4F_The_handler_address_is_not_in_executable_code_;
					gMain.crNote = cColors.crBad;
				}
				vLeft.push_back( gMain );
				if ( puUnwind->vLsda.size() ) {
					CPePropertyGrid::MX_GROUP gData;
					gData.swsTitle = _DEC_WS_792D74AB_Language_specific_data;
					for ( auto & aRow : puUnwind->vLsda ) { fProp( gData, CSecureWString( aRow.first ), CSecureWString( aRow.second ), true ); }
					vLeft.push_back( gData );
				}
			}
			else {
				gMain.swsTitle = _DEC_WS_DEA99585_Handler___Chain;
				fProp( gMain, _DEC_WS_CAC46EBE_Flags, wsFlags.size() ? CSecureWString( wsFlags ) : _DEC_WS_DFA2AFF1_None, false );
				fProp( gMain, _DEC_WS_C100615F_Language_Specific_Handler, _DEC_WS_DFA2AFF1_None, false );
				fProp( gMain, _DEC_WS_4F6176F5_Chained_Record, _DEC_WS_DFA2AFF1_None, false );
				gMain.swsNote = peEntry->bPacked ? _DEC_WS_52E2EF0D_Packed_unwind_data_cannot_specify_a_handler_or_a_chain_ : _DEC_WS_4A186C9D_This_entry_has_no_language_specific_handler_and_no_chained_unwind_record_;
				vLeft.push_back( gMain );
			}
		}

		if ( sTab == MX_IT_RAW ) {
			CPeExceptionDiagram::MX_DATA dRaw;
			if ( peEntry ) {
				dRaw.bValid = true;
				CPeExceptionDiagram::MX_BLOCK bRecord;
				const uint32_t ui32Size = m_eExceptions.RecordSize();
				bRecord.swsTitle = CSecureWString( m_eExceptions.FormatName() );
				bRecord.swsNote = CPeFormat::Dec( ui32Size ) + _DEC_WS_C1D51046__bytes + CPeFormat::Dot() + _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( peEntry->ui32RecordRva, 8 );
				bRecord.vBytes.assign( peEntry->ui8Record, peEntry->ui8Record + ui32Size );
				bRecord.vSegments.push_back( { _DEC_WS_DF0BC666_BeginAddress, 0, 4, X::MX_SG_RECORD } );
				if ( bAmd64 ) {
					bRecord.vSegments.push_back( { _DEC_WS_0486D986_EndAddress, 4, 4, X::MX_SG_RECORD } );
					bRecord.vSegments.push_back( { _DEC_WS_E264D215_UnwindData, 8, 4, X::MX_SG_RECORD } );
				}
				else { bRecord.vSegments.push_back( { peEntry->bPacked ? _DEC_WS_4B978915_Packed_unwind_data : _DEC_WS_E264D215_UnwindData, 4, 4, X::MX_SG_RECORD } ); }
				dRaw.vBlocks.push_back( bRecord );
				if ( puUnwind && puUnwind->vBytes.size() ) {
					CPeExceptionDiagram::MX_BLOCK bUnwind;
					bUnwind.swsTitle = bAmd64 ? _DEC_WS_241A1F5B_UNWIND_INFO : _DEC_WS_AF065804_Unwind_information___xdata_;
					uint32_t ui32Extent = 0;
					for ( auto & aSeg : puUnwind->vSegments ) { ui32Extent = std::max( ui32Extent, aSeg.ui32Start + aSeg.ui32Size ); }
					bUnwind.swsNote = CPeFormat::Dec( ui32Extent ) + _DEC_WS_C1D51046__bytes + CPeFormat::Dot() + _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( puUnwind->ui32Rva, 8 );
					bUnwind.vBytes = puUnwind->vBytes;
					bUnwind.vSegments = puUnwind->vSegments;
					dRaw.vBlocks.push_back( bUnwind );
				}
			}
			else { dRaw.swsMessage = _DEC_WS_39F12A09_Select_an_entry_; }
			m_pedDiagram->SetData( CPeExceptionDiagram::MX_M_RAW, dRaw );
		}

		if ( sTab == MX_IT_DETAILS || sTab == MX_IT_HANDLER ) {
			m_ppgLeft->SetGroups( vLeft );
			m_ppgRight->SetGroups( vRight );
		}
	}

	/**
	 * Enables the inspector buttons.
	 **/
	void CPeExceptionsPage::UpdateButtons() {
		bool bEnable[5] = {};
		if ( m_sSelEntry < m_eExceptions.Entries().size() && m_ppoPeObject ) {
			const auto & eEntry = m_eExceptions.Entries()[m_sSelEntry];
			const X::MX_UNWIND * puUnwind = eEntry.sUnwind < m_eExceptions.Unwinds().size() ? &m_eExceptions.Unwinds()[eEntry.sUnwind] : nullptr;
			uint64_t ui64Off = 0;
			bEnable[0] = eEntry.bRecordFile;
			bEnable[1] = puUnwind && puUnwind->bFile && puUnwind->bReadable;
			bEnable[2] = m_ppoPeObject->RvaToFileOffset( eEntry.ui32Begin, ui64Off );
			bEnable[3] = puUnwind && puUnwind->bHandler && m_ppoPeObject->RvaToFileOffset( puUnwind->ui32HandlerRva, ui64Off );
			bEnable[4] = eEntry.sPrimary < m_eExceptions.Entries().size() && eEntry.sPrimary != m_sSelEntry;
		}
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			if ( m_pwButtons[I] ) { ::EnableWindow( m_pwButtons[I]->Wnd(), bEnable[I] ? TRUE : FALSE ); }
		}
	}

	/**
	 * Selects an entry, clearing the filters if they hide it.
	 *
	 * \param _sEntry The entry.
	 **/
	void CPeExceptionsPage::SelectEntry( size_t _sEntry ) {
		if ( _sEntry >= m_eExceptions.Entries().size() ) { return; }
		if ( !Matches( _sEntry ) ) {
			m_swsFilter.clear();
			m_ui32Kind = MX_KF_ALL;
			if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
			if ( m_pwKind ) { ::SendMessageW( m_pwKind->Wnd(), CB_SETCURSEL, 0, 0 ); }
		}
		m_sSelEntry = _sEntry;
		ApplyFilter();
		if ( m_ptList ) { m_ptList->SetSelectedId( uint32_t( _sEntry ), false ); }
		UpdateInspector();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Performs Find Address.
	 **/
	void CPeExceptionsPage::FindAddress() {
		uint64_t ui64Value = 0;
		m_bFindError = true;
		if ( !ParseHex( ControlText( m_pwFindEdit ), ui64Value ) ) {
			m_swsFindResult = _DEC_WS_1DF74412_Enter_a_hexadecimal_address_;
			Layout();
			return;
		}
		uint64_t ui64Rva = ui64Value;
		if ( m_ui32AddressMode == MX_AM_PREFERRED_VA ) {
			if ( ui64Value < m_eExceptions.ImageBase() || ui64Value - m_eExceptions.ImageBase() > 0xFFFFFFFFULL ) {
				m_swsFindResult = _DEC_WS_97D86D06_The_address_is_outside_the_image_at_its_preferred_base_;
				Layout();
				return;
			}
			ui64Rva = ui64Value - m_eExceptions.ImageBase();
		}
		else if ( m_ui32AddressMode == MX_AM_FILE_OFFSET && m_ppoPeObject ) { ui64Rva = m_ppoPeObject->FileOffsetToRelocAddress( ui64Value ); }
		const size_t sEntry = ui64Rva <= 0xFFFFFFFFULL ? m_eExceptions.FindByRva( uint32_t( ui64Rva ) ) : SIZE_MAX;
		if ( sEntry == SIZE_MAX ) {
			m_swsFindResult = _DEC_WS_678EDB06_No_runtime_function_entry_covers_RVA_ + CPeFormat::Hex( ui64Rva, 8 ) + _DEC_WS_83752C16____Leaf_functions_need_no_entry__so_it_may_still_be_inside_a_function_;
			Layout();
			return;
		}
		const auto & eEntry = m_eExceptions.Entries()[sEntry];
		m_bFindError = false;
		m_swsFindResult = _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( ui64Rva, 8 ) + _DEC_WS_2E426B7B__is__ + CPeFormat::Hex( ui64Rva - eEntry.ui32Begin, 1 ) + _DEC_WS_E4EAA6FC__into_entry_ + IndexText( sEntry ) +
			(m_vNames[sEntry].size() ? _DEC_WS_E1E89EA7___ + m_vNames[sEntry] + _DEC_WS_90B077E1__ : CSecureWString()) + _DEC_WS_0ED4E242__;
		SelectEntry( sEntry );
	}

	/**
	 * Shows the context menu of the list.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeExceptionsPage::ListMenu( INT _iX, INT _iY ) {
		if ( !m_ptList || !m_ppoPeObject ) { return false; }
		const std::vector<uint32_t> vIds = m_ptList->SelectedIds();
		const auto & vEntries = m_eExceptions.Entries();
		const bool bOne = m_sSelEntry < vEntries.size();
		const X::MX_ENTRY * peEntry = bOne ? &vEntries[m_sSelEntry] : nullptr;
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		uint64_t ui64Off = 0;
		const bool bCodeFile = peEntry && m_ppoPeObject->RvaToFileOffset( peEntry->ui32Begin, ui64Off );
		fItem( 1, _DEC_WS_9623F807_Copy_Function__Name, bOne && m_vNames[m_sSelEntry].size() );
		fItem( 2, _DEC_WS_1C63AC22_Copy__Begin_RVA, bOne );
		fItem( 3, _DEC_WS_762C6600_Copy__End_RVA, bOne );
		fItem( 4, _DEC_WS_53F63370_Copy__Unwind_RVA, bOne && !peEntry->bPacked );
		fItem( 5, _DEC_WS_12146221_Copy_File__Offset, bCodeFile );
		fItem( 6, _DEC_WS_E4B584D0_Copy__Preferred_VA, bOne );
		fItem( 7, _DEC_WS_CF3CA396_Copy__Row, bOne );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 8, _DEC_WS_0D2831F4_Select__All, m_vShown.size() != 0 );
		fItem( 9, _DEC_WS_C96A5D04_Find__Shared_Unwind_Records, bOne && peEntry->sUnwind != SIZE_MAX );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 10, _DEC_WS_CEEF8CC8_Go_to_Se_ction, bOne && peEntry->sSection != SIZE_MAX );
		fItem( 11, _DEC_WS_F6949386_Go_to_PE_S_tructure, bOne );
		fItem( 12, _DEC_WS_1E41430C_Open_Function_in__Hex, bCodeFile );
		fItem( 13, _DEC_WS_D8C4ED56_Open_in__Disassembler, bCodeFile );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 14, _DEC_WS_CFCE0313_E_xport_Selected_Entries + CSecureWString( 1, wchar_t( 0x2026 ) ), vIds.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rList = {};
			::GetWindowRect( m_ptList->Wnd(), &rList );
			_iX = rList.left + Scale( 24 );
			_iY = rList.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		if ( !iCmd || !peEntry ) {
			if ( iCmd == 8 ) { m_ptList->SelectAll(); }
			return true;
		}
		auto fJoin = [&]( const std::function<CSecureWString ( const X::MX_ENTRY &, size_t )> &_fFunc ) {
			CSecureWString swsRet;
			for ( uint32_t ui32Id : vIds ) {
				if ( ui32Id >= vEntries.size() ) { continue; }
				const CSecureWString swsOne = _fFunc( vEntries[ui32Id], ui32Id );
				if ( swsOne.empty() ) { continue; }
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += swsOne;
			}
			return swsRet;
		};
		uint64_t ui64Size = uint64_t( peEntry->ui32End ) - peEntry->ui32Begin;
		if ( bCodeFile ) {
			const size_t sSect = m_eExceptions.SectionForRva( peEntry->ui32Begin );
			if ( sSect < m_ppoPeObject->Sections().size() ) {
				const auto & aSect = m_ppoPeObject->Sections()[sSect];
				const uint64_t ui64RawEnd = uint64_t( aSect.PointerToRawData ) + aSect.SizeOfRawData;
				if ( ui64Off < ui64RawEnd ) { ui64Size = std::min( ui64Size, ui64RawEnd - ui64Off ); }
			}
			ui64Size = std::max<uint64_t>( ui64Size, 1 );
		}
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), fJoin( [this]( const X::MX_ENTRY &, size_t _sIdx ) { return m_vNames[_sIdx]; } ) ); break; }
			case 2 : { CopyText( Wnd(), fJoin( []( const X::MX_ENTRY &_eE, size_t ) { return CPeFormat::Hex( _eE.ui32Begin, 8 ); } ) ); break; }
			case 3 : { CopyText( Wnd(), fJoin( []( const X::MX_ENTRY &_eE, size_t ) { return CPeFormat::Hex( _eE.ui32End, 8 ); } ) ); break; }
			case 4 : { CopyText( Wnd(), fJoin( []( const X::MX_ENTRY &_eE, size_t ) { return _eE.bPacked ? CSecureWString() : CPeFormat::Hex( _eE.ui32UnwindRva, 8 ); } ) ); break; }
			case 5 : {
				CopyText( Wnd(), fJoin( [this]( const X::MX_ENTRY &_eE, size_t ) {
					uint64_t ui64O = 0;
					return m_ppoPeObject->RvaToFileOffset( _eE.ui32Begin, ui64O ) ? CPeFormat::Hex( ui64O, 8 ) : CSecureWString();
				} ) );
				break;
			}
			case 6 : { CopyText( Wnd(), fJoin( [this]( const X::MX_ENTRY &_eE, size_t ) { return CPeFormat::Hex( m_eExceptions.ImageBase() + _eE.ui32Begin, m_eExceptions.Is64() ? 16 : 8 ); } ) ); break; }
			case 7 : { CopyText( Wnd(), m_ptList->SelectedText() ); break; }
			case 8 : { m_ptList->SelectAll(); break; }
			case 9 : {
				if ( m_pwFilter ) {
					const size_t sKeep = m_sSelEntry;
					::SetWindowTextW( m_pwFilter->Wnd(), CPeFormat::Hex( peEntry->ui32UnwindRva, 8 ).c_str() );
					m_sSelEntry = sKeep;
					m_ptList->SetSelectedId( uint32_t( sKeep ), false );
					m_ptList->SelectAll();
				}
				break;
			}
			case 10 : { if ( m_fOnAction ) { m_fOnAction( MX_A_GO_TO_SECTION, peEntry->sSection, 0 ); } break; }
			case 11 : {
				if ( m_fOnAction ) {
					const uint64_t ui64Item = uint64_t( m_ppoPeObject->DataDirsOffset() ) + uint64_t( MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION ) * 8;
					m_fOnAction( MX_A_STRUCTURE, ui64Item, 0 );
				}
				break;
			}
			case 12 : { if ( m_fOnAction ) { m_fOnAction( MX_A_CODE_IN_HEX, ui64Off, ui64Size ); } break; }
			case 13 : { if ( m_fOnAction ) { m_fOnAction( MX_A_DISASSEMBLE, ui64Off, ui64Size ); } break; }
			case 14 : {
				std::vector<size_t> vExport;
				for ( uint32_t ui32Id : vIds ) {
					if ( ui32Id < vEntries.size() ) { vExport.push_back( ui32Id ); }
				}
				ExportEntries( vExport );
				break;
			}
			default : {}
		}
		return true;
	}

	/**
	 * Exports entries to a file.
	 *
	 * \param _vEntries The entries.
	 **/
	void CPeExceptionsPage::ExportEntries( const std::vector<size_t> &_vEntries ) {
		if ( _vEntries.empty() ) { return; }
		std::wstring wsFilter;
		auto fAdd = [&]( const CSecureWString &_swsText ) {
			wsFilter += _swsText;
			wsFilter.push_back( L'\0' );
		};
		fAdd( _DEC_WS_EE57A1D5_CSV____csv_ );
		fAdd( _DEC_WS_FA5B93F0___csv );
		fAdd( _DEC_WS_A4541FBB_TSV____tsv_ );
		fAdd( _DEC_WS_E3322605___tsv );
		fAdd( _DEC_WS_A8C628DB_JSON____json_ );
		fAdd( _DEC_WS_2347ECCF___json );
		fAdd( _DEC_WS_66375CCD_Plain_text____txt_ );
		fAdd( _DEC_WS_EEC89EE2___txt );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		const std::wstring wsDefault = _DEC_WS_A0716298_ExceptionTable.c_str();
		std::copy( wsDefault.begin(), wsDefault.end(), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return; }
		const uint32_t ui32Format = std::min<uint32_t>( ofnFile.nFilterIndex ? ofnFile.nFilterIndex - 1 : 0, MX_EF_TEXT );
		std::wstring wsPath = ofnFile.lpstrFile;
		const CSecureWString swsExt[4] = { _DEC_WS_964C8C54__csv, _DEC_WS_8F2539A1__tsv, _DEC_WS_F2909C21__json, _DEC_WS_82DF8146__txt };
		size_t sNameStart = 0;
		for ( size_t I = 0; I < wsPath.size(); ++I ) {
			if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sNameStart = I + 1; }
		}
		if ( wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += swsExt[ui32Format]; }

		const CSecureWString swsTitles[8] = { _DEC_WS_41B24805_Index, _DEC_WS_EBBEAA11_Begin_RVA, _DEC_WS_F723E433_End_RVA, _DEC_WS_57F28B54_Size, _DEC_WS_ECD18F60_Unwind_RVA, _DEC_WS_CAC46EBE_Flags, _DEC_WS_33D8746B_Function, _DEC_WS_7CAC602A_Status };
		const CSecureWString swsKeys[8] = { _DEC_WS_80736701_index, _DEC_WS_7A859515_begin, _DEC_WS_00FC33B1_end, _DEC_WS_F7C0246A_size, _DEC_WS_CC607F1F_unwind, _DEC_WS_0B0541BA_flags, _DEC_WS_CAAE163D_function, _DEC_WS_7B00651C_status };
		const auto & vEntries = m_eExceptions.Entries();
		auto fCells = [&]( size_t _sIdx ) {
			const auto & eEntry = vEntries[_sIdx];
			std::vector<CSecureWString> vCells = {
				CPeFormat::Dec( _sIdx ), CPeFormat::Hex( eEntry.ui32Begin, 8 ), CPeFormat::Hex( eEntry.ui32End, 8 ), CPeFormat::Hex( uint64_t( eEntry.ui32End ) - eEntry.ui32Begin, 1 ),
				eEntry.bPacked ? _DEC_WS_21F6B410_packed : CPeFormat::Hex( eEntry.ui32UnwindRva, 8 ), CSecureWString( m_eExceptions.FlagsText( eEntry.ui8Flags ) ), m_vNames[_sIdx],
				CSecureWString( X::StatusName( eEntry.ui32Status ) ) };
			return vCells;
		};
		std::wstring wsOut;
		const wchar_t wcQuote = L'"';
		auto fCsv = [&]( const CSecureWString &_swsCell ) {
			bool bQuote = false;
			for ( wchar_t wcChar : _swsCell ) { bQuote = bQuote || wcChar == L',' || wcChar == wcQuote || wcChar == L'\r' || wcChar == L'\n'; }
			if ( !bQuote ) {
				wsOut += _swsCell;
				return;
			}
			wsOut.push_back( wcQuote );
			for ( wchar_t wcChar : _swsCell ) {
				if ( wcChar == wcQuote ) { wsOut.push_back( wcQuote ); }
				wsOut.push_back( wcChar );
			}
			wsOut.push_back( wcQuote );
		};
		auto fJson = [&]( const CSecureWString &_swsText ) {
			wsOut.push_back( wcQuote );
			for ( wchar_t wcChar : _swsText ) {
				if ( wcChar == wcQuote || wcChar == L'\\' ) {
					wsOut.push_back( L'\\' );
					wsOut.push_back( wcChar );
				}
				else if ( wcChar < 0x20 ) { wsOut += CSecureWString( 1, L'\\' ) + _DEC_WS_F26D6A3E_u + CPeFormat::Hex( wcChar, 4 ).substr( 2 ); }
				else { wsOut.push_back( wcChar ); }
			}
			wsOut.push_back( wcQuote );
		};
		auto fNewLine = [&]() {
			wsOut.push_back( L'\r' );
			wsOut.push_back( L'\n' );
		};
		if ( ui32Format == MX_EF_JSON ) {
			wsOut.push_back( L'[' );
			fNewLine();
			for ( size_t I = 0; I < _vEntries.size(); ++I ) {
				const std::vector<CSecureWString> vCells = fCells( _vEntries[I] );
				wsOut += _DEC_WS_955F13E4____;
				for ( size_t J = 0; J < 8; ++J ) {
					if ( J ) { wsOut += _DEC_WS_43865999___; }
					fJson( swsKeys[J] );
					wsOut += _DEC_WS_5F1EEC4E___;
					if ( J == 0 ) { wsOut += vCells[J]; }
					else { fJson( vCells[J] ); }
				}
				wsOut.push_back( L'}' );
				if ( I + 1 < _vEntries.size() ) { wsOut.push_back( L',' ); }
				fNewLine();
			}
			wsOut.push_back( L']' );
			fNewLine();
		}
		else {
			const wchar_t wcSep = ui32Format == MX_EF_CSV ? L',' : L'\t';
			for ( size_t J = 0; J < 8; ++J ) {
				if ( J ) { wsOut.push_back( wcSep ); }
				if ( ui32Format == MX_EF_CSV ) { fCsv( swsTitles[J] ); }
				else { wsOut += swsTitles[J]; }
			}
			fNewLine();
			for ( size_t sIdx : _vEntries ) {
				const std::vector<CSecureWString> vCells = fCells( sIdx );
				for ( size_t J = 0; J < 8; ++J ) {
					if ( J ) { wsOut.push_back( wcSep ); }
					if ( ui32Format == MX_EF_CSV ) { fCsv( vCells[J] ); }
					else { wsOut += vCells[J]; }
				}
				fNewLine();
			}
		}
		std::string sUtf8;
		if ( ui32Format != MX_EF_JSON ) {
			sUtf8.push_back( char( 0xEF ) );
			sUtf8.push_back( char( 0xBB ) );
			sUtf8.push_back( char( 0xBF ) );
		}
		if ( wsOut.size() ) {
			const int iLen = ::WideCharToMultiByte( CP_UTF8, 0, wsOut.data(), int( wsOut.size() ), NULL, 0, NULL, NULL );
			if ( iLen > 0 ) {
				const size_t sStart = sUtf8.size();
				sUtf8.resize( sStart + size_t( iLen ) );
				::WideCharToMultiByte( CP_UTF8, 0, wsOut.data(), int( wsOut.size() ), sUtf8.data() + sStart, iLen, NULL, NULL );
			}
		}
		bool bOk = false;
		HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE ) {
			DWORD dwWritten = 0;
			bOk = ::WriteFile( hFile, sUtf8.data(), DWORD( sUtf8.size() ), &dwWritten, NULL ) && dwWritten == sUtf8.size();
			::CloseHandle( hFile );
			if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
		}
		m_bFindError = !bOk;
		m_swsFindResult = bOk ? (_DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( _vEntries.size() ) + (_vEntries.size() == 1 ? _DEC_WS_FF8CFF9A__entry_to_ : _DEC_WS_1CD722C8__entries_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) :
			(_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		Layout();
	}

	/**
	 * Determines whether an entry passes the filters.
	 *
	 * \param _sEntry The entry.
	 * \return Returns true if the entry matches.
	 **/
	bool CPeExceptionsPage::Matches( size_t _sEntry ) const {
		const auto & eEntry = m_eExceptions.Entries()[_sEntry];
		switch ( m_ui32Kind ) {
			case MX_KF_NO_HANDLER : { if ( eEntry.ui8Flags & 7 ) { return false; } break; }
			case MX_KF_EHANDLER : { if ( !(eEntry.ui8Flags & X::MX_UF_EHANDLER) ) { return false; } break; }
			case MX_KF_UHANDLER : { if ( !(eEntry.ui8Flags & X::MX_UF_UHANDLER) ) { return false; } break; }
			case MX_KF_CHAINED : { if ( !(eEntry.ui8Flags & X::MX_UF_CHAININFO) ) { return false; } break; }
			default : {}
		}
		if ( m_swsFilter.empty() ) { return true; }
		std::wstring wsHay;
		wsHay.reserve( 192 );
		AppendLower( wsHay, m_vNames[_sEntry] );
		AppendLower( wsHay, std::wstring( eEntry.sSymbol.begin(), eEntry.sSymbol.end() ) );
		AppendLower( wsHay, CPeFormat::Hex( eEntry.ui32Begin, 8 ) );
		AppendLower( wsHay, CPeFormat::Hex( eEntry.ui32End, 8 ) );
		AppendLower( wsHay, CPeFormat::Hex( m_eExceptions.ImageBase() + eEntry.ui32Begin, m_eExceptions.Is64() ? 16 : 8 ) );
		if ( !eEntry.bPacked ) { AppendLower( wsHay, CPeFormat::Hex( eEntry.ui32UnwindRva, 8 ) ); }
		AppendLower( wsHay, X::StatusName( eEntry.ui32Status ) );
		if ( wsHay.find( m_swsFilter ) != std::wstring::npos ) { return true; }
		if ( eEntry.sUnwind < m_vUnwindHay.size() && m_vUnwindHay[eEntry.sUnwind].find( m_swsFilter ) != std::wstring::npos ) { return true; }
		if ( eEntry.bPacked ) {
			std::wstring wsPacked;
			AppendLower( wsPacked, _DEC_WS_21F6B410_packed );
			for ( auto & aOp : eEntry.vDerived ) { AppendLower( wsPacked, aOp.wsText ); }
			return wsPacked.find( m_swsFilter ) != std::wstring::npos;
		}
		return false;
	}

	/**
	 * Formats an address for the current address mode.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the address, or a dash if it has no file offset in File Offset mode.
	 **/
	CSecureWString CPeExceptionsPage::AddressText( uint32_t _ui32Rva ) const {
		switch ( m_ui32AddressMode ) {
			case MX_AM_PREFERRED_VA : { return CPeFormat::Hex( m_eExceptions.ImageBase() + _ui32Rva, m_eExceptions.Is64() ? 16 : 8 ); }
			case MX_AM_FILE_OFFSET : {
				uint64_t ui64Off = 0;
				if ( m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off ) ) { return CPeFormat::Hex( ui64Off, 8 ); }
				if ( m_ppoPeObject && _ui32Rva && m_ppoPeObject->RvaToFileOffset( _ui32Rva - 1, ui64Off ) ) { return CPeFormat::Hex( ui64Off + 1, 8 ); }
				return CPeFormat::Dash();
			}
			default : { return CPeFormat::Hex( _ui32Rva, 8 ); }
		}
	}

	/**
	 * Formats an RVA with its file offset, if any.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the file offset or a description.
	 **/
	CSecureWString CPeExceptionsPage::FileOffsetText( uint64_t _ui32Rva ) const {
		uint64_t ui64Off = 0;
		if ( m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off ) ) { return CPeFormat::Hex( ui64Off, 8 ); }
		return _DEC_WS_8A484D0E_Not_in_the_file;
	}

	/**
	 * Gets the cells of an entry.
	 *
	 * \param _sEntry The entry.
	 * \return Returns the cells in column order.
	 **/
	std::vector<CSecureWString> CPeExceptionsPage::EntryCells( size_t _sEntry ) const {
		const auto & eEntry = m_eExceptions.Entries()[_sEntry];
		const std::wstring wsFlags = m_eExceptions.FlagsText( eEntry.ui8Flags );
		CSecureWString swsUnwind;
		if ( eEntry.bPacked ) { swsUnwind = _DEC_WS_265AB126_Packed; }
		else if ( !eEntry.ui32UnwindRva ) { swsUnwind = CPeFormat::Dash(); }
		else { swsUnwind = AddressText( eEntry.ui32UnwindRva ); }
		return { IndexText( _sEntry ), AddressText( eEntry.ui32Begin ), AddressText( eEntry.ui32End ), CPeFormat::Hex( uint64_t( eEntry.ui32End ) - eEntry.ui32Begin, 3 ), swsUnwind,
			wsFlags.size() ? CSecureWString( wsFlags ) : CPeFormat::Dash(), m_vNames[_sEntry].size() ? m_vNames[_sEntry] : CPeFormat::Dash(), StatusLabel( eEntry.ui32Status ) };
	}

	/**
	 * Gets the display name of a symbol.
	 *
	 * \param _sName The raw name.
	 * \return Returns the demangled name, or the raw name.
	 **/
	CSecureWString CPeExceptionsPage::DisplayName( const std::string &_sName ) {
		if ( _sName.empty() ) { return CSecureWString(); }
		std::string sDemangled;
		if ( CDemangler::IsMangled( _sName ) && CDemangler::Demangle( _sName, sDemangled ) && sDemangled.size() ) { return CPeFormat::Wide( sDemangled ); }
		return CPeFormat::Wide( _sName );
	}

	/**
	 * Gets the index text of an entry.
	 *
	 * \param _sEntry The entry.
	 * \return Returns the index (1-based, at least two digits).
	 **/
	CSecureWString CPeExceptionsPage::IndexText( size_t _sEntry ) const {
		CSecureWString swsRet = CPeFormat::Dec( _sEntry + 1 );
		const size_t sDigits = std::max<size_t>( CPeFormat::Dec( m_eExceptions.Entries().size() ).size(), 2 );
		while ( swsRet.size() < sDigits ) { swsRet.insert( swsRet.begin(), L'0' ); }
		return swsRet;
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _ui32Status The status (CPeExceptions::MX_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeExceptionsPage::StatusColor( uint32_t _ui32Status ) const {
		switch ( _ui32Status ) {
			case X::MX_S_OK : { return Colors().crGood; }
			case X::MX_S_WARNING : { return Colors().crWarning; }
			case X::MX_S_INVALID : { return Colors().crBad; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the text of a status with its symbol.
	 *
	 * \param _ui32Status The status (CPeExceptions::MX_STATUS).
	 * \return Returns the text.
	 **/
	CSecureWString CPeExceptionsPage::StatusLabel( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case X::MX_S_OK : { return CSecureWString( 1, wchar_t( 0x2713 ) ) + _DEC_WS_51E35420__OK; }
			case X::MX_S_WARNING : { return CSecureWString( 1, wchar_t( 0x26A0 ) ) + _DEC_WS_8ECBC71B__Warning; }
			case X::MX_S_INVALID : { return CSecureWString( 1, wchar_t( 0x2715 ) ) + _DEC_WS_351C215D__Invalid; }
			default : { return _DEC_WS_BC6D3BE3_Unsupported; }
		}
	}

	/**
	 * Parses a hexadecimal number.
	 *
	 * \param _wsText The text.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the text is a hexadecimal number of at most 16 digits.
	 **/
	bool CPeExceptionsPage::ParseHex( const std::wstring &_wsText, uint64_t &_ui64Value ) {
		std::wstring wsClean;
		for ( wchar_t wcChar : _wsText ) {
			if ( wcChar == L' ' || wcChar == L'_' || wcChar == L'\'' || wcChar == L'`' || wcChar == L'\t' || wcChar == wchar_t( 0x2019 ) ) { continue; }
			wsClean.push_back( wcChar );
		}
		if ( wsClean.size() > 2 && wsClean[0] == L'0' && (wsClean[1] == L'x' || wsClean[1] == L'X') ) { wsClean.erase( 0, 2 ); }
		else if ( wsClean.size() > 1 && (wsClean.back() == L'h' || wsClean.back() == L'H') ) { wsClean.pop_back(); }
		while ( wsClean.size() > 1 && wsClean[0] == L'0' ) { wsClean.erase( wsClean.begin() ); }
		if ( wsClean.empty() || wsClean.size() > 16 ) { return false; }
		uint64_t ui64Value = 0;
		for ( wchar_t wcChar : wsClean ) {
			uint32_t ui32D = 0;
			if ( wcChar >= L'0' && wcChar <= L'9' ) { ui32D = uint32_t( wcChar - L'0' ); }
			else if ( wcChar >= L'a' && wcChar <= L'f' ) { ui32D = uint32_t( wcChar - L'a' ) + 10; }
			else if ( wcChar >= L'A' && wcChar <= L'F' ) { ui32D = uint32_t( wcChar - L'A' ) + 10; }
			else { return false; }
			ui64Value = (ui64Value << 4) | ui32D;
		}
		_ui64Value = ui64Value;
		return true;
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeExceptionsPage::ControlText( const CWidget * _pwControl ) {
		std::wstring wsRet;
		if ( !_pwControl || !_pwControl->Wnd() ) { return wsRet; }
		const int iLen = ::GetWindowTextLengthW( _pwControl->Wnd() );
		if ( iLen <= 0 || iLen > 32768 ) { return wsRet; }
		wsRet.resize( size_t( iLen ) + 1 );
		const int iGot = ::GetWindowTextW( _pwControl->Wnd(), wsRet.data(), iLen + 1 );
		wsRet.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
		return wsRet;
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeExceptionsPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top in content coordinates.
	 **/
	int CPeExceptionsPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 6 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeExceptionsPage::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = _pwButton->GetTextW();
		int iW = Scale( 72 );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			iW = std::max( iW, TextWidth( hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 24 ) );
			::ReleaseDC( Wnd(), hDc );
		}
		return iW;
	}

	/**
	 * Draws the control.
	 **/
	void CPeExceptionsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_213551C2_Exception_Table;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = CSecureWString( m_eExceptions.ArchName() ) + CPeFormat::Dot() + CSecureWString( m_eExceptions.FormatName() );
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		{
			int iX = iMargin;
			const int iTop = rTitle.bottom + Scale( 6 );
			for ( auto & aPart : m_vSummary ) {
				const int iLabW = TextWidth( _hDc, aPart.first.c_str(), MX_F_SMALL );
				const int iValW = TextWidth( _hDc, aPart.second.c_str(), MX_F_MONO );
				if ( iX + iLabW + iValW > iMargin + iWidth ) { break; }
				Text( _hDc, aPart.first.c_str(), LSW_RECT( iX, iTop, iX + iLabW, iTop + iSmallH + Scale( 2 ) ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iX += iLabW + Scale( 5 );
				Text( _hDc, aPart.second.c_str(), LSW_RECT( iX, iTop, iX + iValW, iTop + iSmallH + Scale( 2 ) ), MX_F_MONO, cColors.crText, uiLine );
				iX += iValW + Scale( 18 );
			}
		}
		auto fCard = [&]( const LSW_RECT &_rCard ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};

		if ( m_rMessageCard.right > m_rMessageCard.left ) {
			fCard( m_rMessageCard );
			CSecureWString swsHead, swsBody;
			if ( !m_eExceptions.Present() ) {
				swsHead = _DEC_WS_BFFC03D5_No_exception_directory;
				if ( m_eExceptions.Arch() == X::MX_A_IA32 ) {
					swsBody = _DEC_WS_627ED3F8_IA_32_images_do_not_use_table_based_exception_handling___Structured_exception_handlers_are_registered_at_run_time_through_the_FS__0__chain__and_the_SafeSEH_handler_table_is_part_of_the_load_configuration_;
				}
				else if ( m_eExceptions.Arch() == X::MX_A_OTHER ) { swsBody = _DEC_WS_FA10B8B1_This_image_has_no_exception_directory_; }
				else { swsBody = _DEC_WS_39F9089E_This_image_has_no_exception_directory__so_the_system_cannot_unwind_through_its_functions___Exceptions_that_pass_through_this_code_will_terminate_the_process_; }
			}
			else {
				swsHead = _DEC_WS_83216200_No_decoder_for_this_machine;
				swsBody = _DEC_WS_75E34F9D_The_exception_directory__ + CPeFormat::Dec( m_eExceptions.DirectorySize() ) + _DEC_WS_25744A49__bytes_at_RVA_ + CPeFormat::Hex( m_eExceptions.DirectoryRva(), 8 ) +
					_DEC_WS_58E8F82B___is_present__but_PE_Works_cannot_decode_ + CSecureWString( m_eExceptions.ArchName() ) + _DEC_WS_5F842AB4__records___The_Data_Directories_page_can_open_its_bytes_in_Deus_Hex_Machina_;
			}
			LSW_RECT rHead( m_rMessageCard.left + iPad, fY( m_rMessageCard.top + iPad ), m_rMessageCard.right - iPad, fY( m_rMessageCard.top + iPad ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, swsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			LSW_RECT rBody( rHead.left, rHead.bottom + Scale( 6 ), rHead.right, fY( m_rMessageCard.bottom - iPad ) );
			Text( _hDc, swsBody.c_str(), rBody, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}

		fCard( m_rToolbarCard );
		fCard( m_rListCard );
		fCard( m_rInspectorCard );
		{
			const CSecureWString swsLabels[3] = { _DEC_WS_2AFBB7F7_Kind_, _DEC_WS_AFE84ACB_Addresses_, _DEC_WS_1426D175_Find_address_ };
			for ( size_t I = 0; I < 3; ++I ) {
				LSW_RECT rLabel( m_ptLabels[I].x, fY( m_ptLabels[I].y ), m_ptLabels[I].x + Scale( 140 ), fY( m_ptLabels[I].y ) + m_iCtrlH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
			const CSecureWString swsResult = m_swsFindResult.size() ? m_swsFindResult : _DEC_WS_BD407608_Find_the_entry_that_contains_an_address_;
			LSW_RECT rResult( m_iFindResultX, fY( m_ptLabels[2].y ), m_rToolbarCard.right - iPad, fY( m_ptLabels[2].y ) + m_iCtrlH );
			Text( _hDc, swsResult.c_str(), rResult, MX_F_SMALL, m_swsFindResult.empty() ? cColors.crSubtle : (m_bFindError ? cColors.crWarning : cColors.crGood), uiLine );
		}
		{
			const int iFootTop = fY( m_iListFootY );
			LSW_RECT rLine( m_rListCard.left + 1, iFootTop, m_rListCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rListCard.left + iPad, iFootTop, m_rListCard.right - iPad, fY( m_rListCard.bottom ) );
			const CSecureWString swsRight = _DEC_WS_91B3A564_End_address_is_exclusive;
			const int iRightW = TextWidth( _hDc, swsRight.c_str(), MX_F_SMALL );
			Text( _hDc, swsRight.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			const CSecureWString swsLeft = CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_eExceptions.Entries().size() ) + _DEC_WS_2CC0D184__entries + CPeFormat::Dot() +
				CPeFormat::Dec( m_sShownUnwinds ) + (m_sShownUnwinds == 1 ? _DEC_WS_832538EA__distinct_unwind_record : _DEC_WS_5B52E155__distinct_unwind_records) + (m_eExceptions.Limited() ? _DEC_WS_4D12D0E7___the_table_was_truncated_ : CSecureWString());
			LSW_RECT rLeft = rFoot;
			rLeft.right = std::max<LONG>( rFoot.left, rFoot.right - iRightW - Scale( 12 ) );
			Text( _hDc, swsLeft.c_str(), rLeft, MX_F_SMALL, cColors.crSubtle, uiLine );
		}
		{
			const int iTop = fY( m_iInspectorHeadY );
			CSecureWString swsHead = _DEC_WS_E2AC92F1_No_entry_selected;
			const bool bSel = m_sSelEntry < m_eExceptions.Entries().size();
			if ( bSel ) {
				swsHead = (m_vNames[m_sSelEntry].size() ? m_vNames[m_sSelEntry] : (_DEC_WS_BEEE9AD2_Entry_ + IndexText( m_sSelEntry ))) + CPeFormat::Dot() + CPeFormat::Hex( m_eExceptions.Entries()[m_sSelEntry].ui32Begin, 8 );
			}
			LSW_RECT rHead( m_rInspectorCard.left + iPad, iTop, m_rInspectorCard.right - iPad, iTop + FontHeight( MX_F_BOLD ) + Scale( 2 ) );
			Text( _hDc, swsHead.c_str(), rHead, bSel ? MX_F_BOLD : MX_F_NORMAL, bSel ? cColors.crText : cColors.crSubtle, uiLine );
		}
		if ( m_ptsTabs && m_ptsTabs->Selected() == MX_IT_CODES && m_sSelEntry < m_eExceptions.Entries().size() ) {
			const auto & eEntry = m_eExceptions.Entries()[m_sSelEntry];
			const X::MX_UNWIND * puUnwind = eEntry.sUnwind < m_eExceptions.Unwinds().size() ? &m_eExceptions.Unwinds()[eEntry.sUnwind] : nullptr;
			std::vector<std::pair<CSecureWString, CSecureWString>> vHead;
			if ( eEntry.bPacked ) {
				vHead.push_back( { _DEC_WS_4B978915_Packed_unwind_data, CSecureWString() } );
				vHead.push_back( { _DEC_WS_06D19B84_Length, CPeFormat::Dec( uint64_t( eEntry.ui32End ) - eEntry.ui32Begin ) + _DEC_WS_4C8F16E1__B } );
			}
			else if ( puUnwind && m_eExceptions.Arch() == X::MX_A_AMD64 ) {
				const std::wstring wsFlags = m_eExceptions.FlagsText( puUnwind->ui8Flags );
				vHead.push_back( { _DEC_WS_70A1EA5F_Version, CPeFormat::Dec( puUnwind->ui8Version ) } );
				vHead.push_back( { _DEC_WS_CAC46EBE_Flags, wsFlags.size() ? CSecureWString( wsFlags ) : CPeFormat::Dash() } );
				vHead.push_back( { _DEC_WS_2D654C79_Prolog, CPeFormat::Dec( puUnwind->ui8SizeOfProlog ) + _DEC_WS_4C8F16E1__B } );
				vHead.push_back( { _DEC_WS_09B51AD4_Slots, CPeFormat::Dec( puUnwind->ui8CountOfCodes ) } );
				vHead.push_back( { _DEC_WS_743913C9_Frame, puUnwind->ui8FrameRegister ? CSecureWString( X::Amd64Register( puUnwind->ui8FrameRegister ) ) : _DEC_WS_DFA2AFF1_None } );
			}
			else if ( puUnwind ) {
				vHead.push_back( { _DEC_WS_70A1EA5F_Version, CPeFormat::Dec( puUnwind->ui8Version ) } );
				vHead.push_back( { _DEC_WS_06D19B84_Length, CPeFormat::Dec( puUnwind->ui32FunctionLength ) + _DEC_WS_4C8F16E1__B } );
				vHead.push_back( { _DEC_WS_E8E5E646_Code_bytes, CPeFormat::Dec( puUnwind->ui32CodeBytes ) } );
				vHead.push_back( { _DEC_WS_C594841D_Epilogs, puUnwind->bE ? _DEC_WS_DC93347F_1__packed_ : CPeFormat::Dec( puUnwind->ui32EpilogCount ) } );
				vHead.push_back( { _DEC_WS_5C2A2C51_Handler, (puUnwind->ui8Flags & X::MX_UF_EHANDLER) ? _DEC_WS_4DAA7349_Yes : _DEC_WS_F22E0CBD_No } );
			}
			int iX = m_rInspectorCard.left + iPad;
			const int iTop = fY( m_iContentTop );
			const int iH = FontHeight( MX_F_NORMAL ) + Scale( 2 );
			for ( auto & aPart : vHead ) {
				const int iLabW = TextWidth( _hDc, aPart.first.c_str(), MX_F_SMALL );
				Text( _hDc, aPart.first.c_str(), LSW_RECT( iX, iTop, iX + iLabW, iTop + iH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iX += iLabW + Scale( 5 );
				if ( aPart.second.size() ) {
					const int iValW = TextWidth( _hDc, aPart.second.c_str(), MX_F_BOLD );
					Text( _hDc, aPart.second.c_str(), LSW_RECT( iX, iTop, iX + iValW, iTop + iH ), MX_F_BOLD, cColors.crText, uiLine );
					iX += iValW;
				}
				iX += Scale( 18 );
			}
			const int iHeadH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
			const int iTableTitle = fY( m_iContentTop + iHeadH );
			const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
			RECT rCodes = {};
			::GetWindowRect( m_ptCodes->Wnd(), &rCodes );
			const int iCodesW = int( rCodes.right - rCodes.left );
			Text( _hDc, (eEntry.bPacked ? _DEC_WS_E08703C9_Implied_instructions : _DEC_WS_78470FE9_Decoded_unwind_operations).c_str(), LSW_RECT( m_rInspectorCard.left + iPad, iTableTitle, m_rInspectorCard.left + iPad + iCodesW, iTableTitle + iTitleH ),
				MX_F_BOLD, cColors.crText, uiLine );
			if ( m_swsCodesNote.size() ) {
				LSW_RECT rNote( m_rInspectorCard.left + iPad, fY( m_iCodesNoteY ), m_rInspectorCard.left + iPad + iCodesW, fY( m_iCodesNoteY ) + iSmallH * 2 + Scale( 4 ) );
				Text( _hDc, m_swsCodesNote.c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			}
			RECT rDiag = {};
			::GetWindowRect( m_pedDiagram->Wnd(), &rDiag );
			const int iDiagW = int( rDiag.right - rDiag.left );
			Text( _hDc, _DEC_WS_2DA32C94_Stack_layout_after_prolog.c_str(), LSW_RECT( m_ptStackTitle.x, fY( m_ptStackTitle.y ), m_ptStackTitle.x + iDiagW, fY( m_ptStackTitle.y ) + iTitleH ), MX_F_BOLD, cColors.crText, uiLine );
			if ( m_swsStackNote.size() ) {
				LSW_RECT rNote( m_ptStackTitle.x, fY( m_iStackNoteY ), m_ptStackTitle.x + iDiagW, fY( m_iStackNoteY ) + iSmallH * 2 + Scale( 4 ) );
				Text( _hDc, m_swsStackNote.c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			}
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeExceptionsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeExceptionsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						CSecureWString swsFilter = ControlText( m_pwFilter );
						while ( swsFilter.size() && swsFilter.back() == L' ' ) { swsFilter.pop_back(); }
						while ( swsFilter.size() && swsFilter.front() == L' ' ) { swsFilter.erase( swsFilter.begin() ); }
						for ( auto & aChar : swsFilter ) {
							if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar + 32 ); }
						}
						m_swsFilter = swsFilter;
						ApplyFilter();
						UpdateInspector();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_KIND : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwKind ) {
						const LRESULT lrSel = ::SendMessageW( m_pwKind->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32Kind = (lrSel >= 0 && lrSel <= LRESULT( MX_KF_CHAINED )) ? uint32_t( lrSel ) : MX_KF_ALL;
						ApplyFilter();
						UpdateInspector();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwAddresses ) {
						const LRESULT lrSel = ::SendMessageW( m_pwAddresses->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32AddressMode = (lrSel >= 0 && lrSel <= LRESULT( MX_AM_FILE_OFFSET )) ? uint32_t( lrSel ) : MX_AM_RVA;
						FillList();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FIND : {
					if ( _wCtrlCode == BN_CLICKED ) { FindAddress(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_RECORD_IN_HEX : {}			MX_FALLTHROUGH
				case MX_CI_UNWIND_IN_HEX : {}			MX_FALLTHROUGH
				case MX_CI_DISASSEMBLE : {}				MX_FALLTHROUGH
				case MX_CI_DISASSEMBLE_HANDLER : {}		MX_FALLTHROUGH
				case MX_CI_GO_TO_PRIMARY : {
					if ( _wCtrlCode != BN_CLICKED || m_sSelEntry >= m_eExceptions.Entries().size() || !m_ppoPeObject ) { return LSW_H_HANDLED; }
					const auto & eEntry = m_eExceptions.Entries()[m_sSelEntry];
					const X::MX_UNWIND * puUnwind = eEntry.sUnwind < m_eExceptions.Unwinds().size() ? &m_eExceptions.Unwinds()[eEntry.sUnwind] : nullptr;
					uint64_t ui64Off = 0;
					if ( _wId == MX_CI_GO_TO_PRIMARY ) {
						if ( eEntry.sPrimary < m_eExceptions.Entries().size() && eEntry.sPrimary != m_sSelEntry ) { SelectEntry( eEntry.sPrimary ); }
						return LSW_H_HANDLED;
					}
					if ( !m_fOnAction ) { return LSW_H_HANDLED; }
					if ( _wId == MX_CI_RECORD_IN_HEX ) {
						if ( eEntry.bRecordFile ) { m_fOnAction( MX_A_RECORD_IN_HEX, eEntry.ui64RecordOffset, m_eExceptions.RecordSize() ); }
					}
					else if ( _wId == MX_CI_UNWIND_IN_HEX ) {
						if ( puUnwind && puUnwind->bFile ) {
							uint32_t ui32Extent = 4;
							for ( auto & aSeg : puUnwind->vSegments ) { ui32Extent = std::max( ui32Extent, aSeg.ui32Start + aSeg.ui32Size ); }
							m_fOnAction( MX_A_UNWIND_IN_HEX, puUnwind->ui64Offset, ui32Extent );
						}
					}
					else if ( _wId == MX_CI_DISASSEMBLE ) {
						if ( m_ppoPeObject->RvaToFileOffset( eEntry.ui32Begin, ui64Off ) ) { m_fOnAction( MX_A_DISASSEMBLE, ui64Off, std::max<uint64_t>( uint64_t( eEntry.ui32End ) - eEntry.ui32Begin, 1 ) ); }
					}
					else if ( puUnwind && puUnwind->bHandler && m_ppoPeObject->RvaToFileOffset( puUnwind->ui32HandlerRva, ui64Off ) ) {
						m_fOnAction( MX_A_DISASSEMBLE, ui64Off, 1 );
					}
					return LSW_H_HANDLED;
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeExceptionsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeExceptionsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const int iPage = std::max( int( ClientRect().Height() ) - Scale( 40 ), Scale( 40 ) );
		switch ( _uiKeyCode ) {
			case VK_UP : { SetScrollY( m_iScrollY - Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_DOWN : { SetScrollY( m_iScrollY + Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_PRIOR : { SetScrollY( m_iScrollY - iPage ); return LSW_H_HANDLED; }
			case VK_NEXT : { SetScrollY( m_iScrollY + iPage ); return LSW_H_HANDLED; }
			case VK_HOME : { SetScrollY( 0 ); return LSW_H_HANDLED; }
			case VK_END : { SetScrollY( m_iContentH ); return LSW_H_HANDLED; }
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
