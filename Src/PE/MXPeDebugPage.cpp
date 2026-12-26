#include "MXPeDebugPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeExceptions.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <set>

namespace mx {

	namespace {

		typedef CPeDebugInfo											D;
		typedef CSymbolManager											M;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		void															AppendLower( std::wstring &_wsOut, const std::wstring &_wsText ) {
			for ( wchar_t wcChar : _wsText ) { _wsOut.push_back( (wcChar >= L'A' && wcChar <= L'Z') ? wchar_t( wcChar + 32 ) : wcChar ); }
			_wsOut.push_back( L' ' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													CheckMark() { return CSecureWString( 1, wchar_t( 0x2713 ) ); }

		CSecureWString													CrossMark() { return CSecureWString( 1, wchar_t( 0x2715 ) ); }

		CSecureWString													CautionMark() { return CSecureWString( 1, wchar_t( 0x26A0 ) ); }

	}

	// == CPeDebugDiagram.
	/**
	 * Sets what is drawn.
	 *
	 * \param _ui32Mode The mode (MX_MODE).
	 * \param _dData The data.
	 **/
	void CPeDebugDiagram::SetData( uint32_t _ui32Mode, const MX_DATA &_dData ) {
		m_ui32Mode = _ui32Mode;
		m_dData = _dData;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the color of a kind of segment.
	 *
	 * \param _ui32Kind The kind (CPeDebugInfo::MX_SEGMENT_KIND).
	 * \return Returns the color.
	 **/
	COLORREF CPeDebugDiagram::KindColor( uint32_t _ui32Kind ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui32Kind ) {
			case D::MX_SK_HEADER : { return cColors.crAccent; }
			case D::MX_SK_SIGNATURE : { return RGB( 0x3F, 0x9C, 0xC8 ); }
			case D::MX_SK_GUID : { return RGB( 0x5B, 0x7B, 0xE0 ); }
			case D::MX_SK_AGE : { return RGB( 0xD9, 0xA4, 0x41 ); }
			case D::MX_SK_TEXT : { return RGB( 0x5F, 0xB0, 0x6A ); }
			case D::MX_SK_ADDRESS : { return RGB( 0x8E, 0x6C, 0xD9 ); }
			case D::MX_SK_SIZE : { return RGB( 0xC8, 0x6A, 0x3F ); }
			case D::MX_SK_DATA : { return RGB( 0xC8, 0x5A, 0x9A ); }
			case D::MX_SK_PADDING : { return cColors.crDisabled; }
			default : { return cColors.crSubtle; }
		}
	}

	/**
	 * Lays out and optionally draws the content.
	 *
	 * \param _hDc The device context, or NULL to measure only.
	 * \param _iWidth The width.
	 * \return Returns the height of the content.
	 **/
	int CPeDebugDiagram::Render( HDC _hDc, int _iWidth ) const {
		const MX_COLORS & cColors = Colors();
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iNormalH = FontHeight( MX_F_NORMAL );
		const int iBoldH = FontHeight( MX_F_BOLD );
		const int iMonoH = FontHeight( MX_F_MONO );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fText = [&]( const CSecureWString &_swsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			if ( _hDc ) { Text( _hDc, _swsText.c_str(), _rRect, _fFont, _crColor, _uiFormat ); }
		};
		auto fLegend = [&]( int _iY, const std::vector<std::pair<COLORREF, CSecureWString>> &_vItems ) {
			int iX = 0, iY = _iY;
			const int iDot = Scale( 8 );
			for ( auto & aItem : _vItems ) {
				const int iTextW = _hDc ? TextWidth( _hDc, aItem.second.c_str(), MX_F_SMALL ) : Scale( 120 );
				const int iItemW = iDot + Scale( 6 ) + iTextW;
				if ( iX && iX + iItemW > _iWidth ) {
					iX = 0;
					iY += iSmallH + Scale( 6 );
				}
				if ( _hDc ) {
					const int iDotY = iY + (iSmallH - iDot) / 2;
					FillRoundRect( _hDc, LSW_RECT( iX, iDotY, iX + iDot, iDotY + iDot ), iDot / 2, aItem.first, aItem.first, false );
					fText( aItem.second, LSW_RECT( iX + iDot + Scale( 6 ), iY, iX + iItemW, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				}
				iX += iItemW + Scale( 16 );
			}
			return iY + iSmallH;
		};
		if ( !m_dData.bValid ) {
			const int iH = iSmallH * 2 + Scale( 8 );
			fText( m_dData.swsMessage, LSW_RECT( 0, 0, _iWidth, iH ), MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return iH;
		}
		if ( m_ui32Mode == MX_M_LAYOUT ) {
			int iY = 0;
			fText( m_dData.swsTitle, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
			iY += iBoldH + Scale( 12 );
			uint32_t ui32Total = 0;
			bool bValues = false;
			for ( auto & aBox : m_dData.vBoxes ) {
				ui32Total += std::max<uint32_t>( aBox.ui32Weight, 1 );
				bValues = bValues || aBox.swsValue.size();
			}
			const int iGap = Scale( 4 );
			const int iBoxH = iBoldH + iSmallH + Scale( 18 ) + (bValues ? iMonoH + Scale( 10 ) : 0);
			const int iAvail = std::max( _iWidth - iGap * int( m_dData.vBoxes.size() ? m_dData.vBoxes.size() - 1 : 0 ), Scale( 40 ) );
			int iX = 0;
			uint32_t ui32Used = 0;
			for ( size_t I = 0; I < m_dData.vBoxes.size() && ui32Total; ++I ) {
				const MX_BOX & bBox = m_dData.vBoxes[I];
				ui32Used += std::max<uint32_t>( bBox.ui32Weight, 1 );
				const int iRight = (I + 1 == m_dData.vBoxes.size()) ? _iWidth : int( int64_t( iAvail ) * ui32Used / ui32Total ) + iGap * int( I );
				if ( _hDc ) {
					const COLORREF crKind = KindColor( bBox.ui32Kind );
					LSW_RECT rBox( iX, iY, iRight, iY + iBoxH );
					FillRoundRect( _hDc, rBox, Scale( 6 ), Blend( cColors.crBack, crKind, 0.18 ), Blend( cColors.crBack, crKind, 0.30 ), true );
					int iTy = iY + Scale( 8 );
					fText( bBox.swsTitle, LSW_RECT( iX + Scale( 4 ), iTy, iRight - Scale( 4 ), iTy + iBoldH ), MX_F_BOLD, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
					iTy += iBoldH + Scale( 4 );
					fText( bBox.swsSize, LSW_RECT( iX + Scale( 4 ), iTy, iRight - Scale( 4 ), iTy + iSmallH ), MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
					iTy += iSmallH + Scale( 6 );
					if ( bBox.swsValue.size() ) {
						const int iVw = std::min( TextWidth( _hDc, bBox.swsValue.c_str(), MX_F_MONO ) + Scale( 12 ), iRight - iX - Scale( 8 ) );
						const int iVx = iX + (iRight - iX - iVw) / 2;
						LSW_RECT rValue( iVx, iTy, iVx + iVw, iTy + iMonoH + Scale( 4 ) );
						FillRoundRect( _hDc, rValue, Scale( 3 ), Blend( cColors.crBack, crKind, 0.08 ), Blend( cColors.crBack, crKind, 0.08 ), false );
						fText( bBox.swsValue, rValue, MX_F_MONO, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
					}
				}
				iX = iRight + iGap;
			}
			iY += iBoxH + Scale( 12 );
			if ( m_dData.swsNote.size() ) {
				fText( m_dData.swsNote, LSW_RECT( 0, iY, _iWidth, iY + iNormalH ), MX_F_NORMAL, cColors.crSubtle, uiLine );
				iY += iNormalH;
			}
			return iY;
		}

		const int iChip = std::max( Scale( 20 ), iMonoH + Scale( 4 ) );
		const int iStep = iChip + Scale( 2 );
		const int iLabelW = _hDc ? TextWidth( _hDc, _DEC_WS_6528D9E9_0x00000000.c_str(), MX_F_MONO ) + Scale( 12 ) : Scale( 90 );
		const int iAsciiW = _hDc ? TextWidth( _hDc, _DEC_WS_A2006B64_0000000000000000.c_str(), MX_F_MONO ) + Scale( 16 ) : Scale( 140 );
		uint32_t ui32PerRow = 16;
		bool bAscii = true;
		if ( iLabelW + iStep * 16 + Scale( 6 ) + iAsciiW > _iWidth ) {
			if ( iLabelW + iStep * 16 + Scale( 6 ) <= _iWidth ) { bAscii = false; }
			else {
				ui32PerRow = 8;
				bAscii = iLabelW + iStep * 8 + Scale( 6 ) + iAsciiW / 2 <= _iWidth;
			}
		}
		int iY = 0;
		for ( size_t R = 0; R < m_dData.vRegions.size(); ++R ) {
			const MX_REGION & rReg = m_dData.vRegions[R];
			if ( R ) { iY += Scale( 16 ); }
			fText( rReg.swsTitle, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
			if ( _hDc && rReg.swsNote.size() ) {
				const int iTitleW = TextWidth( _hDc, rReg.swsTitle.c_str(), MX_F_BOLD );
				fText( rReg.swsNote, LSW_RECT( iTitleW + Scale( 10 ), iY, _iWidth, iY + iBoldH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			}
			iY += iBoldH + Scale( 8 );
			std::vector<uint32_t> vKinds( rReg.vBytes.size(), D::MX_SK_UNKNOWN );
			for ( auto & aSeg : rReg.vSegments ) {
				for ( uint64_t I = aSeg.ui32Start; I < uint64_t( aSeg.ui32Start ) + aSeg.ui32Size && I < vKinds.size(); ++I ) { vKinds[size_t( I )] = aSeg.ui32Kind; }
			}
			for ( size_t sRow = 0; sRow < rReg.vBytes.size(); sRow += ui32PerRow ) {
				if ( _hDc ) {
					fText( CPeFormat::Hex( rReg.ui64Base + sRow, 8 ), LSW_RECT( 0, iY, iLabelW, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
					CSecureWString swsAscii;
					for ( uint32_t I = 0; I < ui32PerRow; ++I ) {
						const size_t sIdx = sRow + I;
						if ( sIdx >= rReg.vBytes.size() ) { break; }
						const COLORREF crKind = KindColor( vKinds[sIdx] );
						const int iX = iLabelW + int( I ) * iStep + (I >= ui32PerRow / 2 ? Scale( 6 ) : 0);
						LSW_RECT rChip( iX, iY, iX + iChip, iY + iChip );
						const bool bKnown = vKinds[sIdx] != D::MX_SK_UNKNOWN;
						FillRoundRect( _hDc, rChip, Scale( 3 ), Blend( cColors.crBack, crKind, bKnown ? 0.22 : 0.06 ), Blend( cColors.crBack, crKind, bKnown ? 0.5 : 0.2 ), true );
						fText( CSecureWString( CPeFormat::Hex( rReg.vBytes[sIdx], 2 ).substr( 2 ) ), rChip, MX_F_MONO, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
						const uint8_t ui8B = rReg.vBytes[sIdx];
						swsAscii.push_back( (ui8B >= 0x20 && ui8B < 0x7F) ? wchar_t( ui8B ) : L'.' );
					}
					if ( bAscii ) {
						const int iAx = iLabelW + int( ui32PerRow ) * iStep + Scale( 14 );
						fText( swsAscii, LSW_RECT( iAx, iY, _iWidth, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					}
				}
				iY += iStep;
			}
			if ( rReg.vBytes.empty() ) {
				fText( _DEC_WS_F55472A5_No_bytes_, LSW_RECT( 0, iY, _iWidth, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iY += iSmallH + Scale( 4 );
			}
			if ( rReg.ui64Hidden ) {
				fText( Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( rReg.ui64Hidden ) + _DEC_WS_F400E60A__more_bytes_are_not_shown__use_Data_in_Hex_, LSW_RECT( 0, iY, _iWidth, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iY += iSmallH + Scale( 4 );
			}
			iY += Scale( 6 );
			std::vector<std::pair<COLORREF, CSecureWString>> vLegend;
			std::set<std::wstring> sLabels;
			for ( auto & aSeg : rReg.vSegments ) {
				if ( sLabels.size() >= 14 ) { break; }
				if ( sLabels.insert( aSeg.wsLabel ).second ) { vLegend.push_back( { KindColor( aSeg.ui32Kind ), CSecureWString( aSeg.wsLabel ) } ); }
			}
			if ( vLegend.size() ) { iY = fLegend( iY, vLegend ); }
		}
		return iY;
	}

	// == CPeDebugPage.
	CPeDebugPage::~CPeDebugPage() {
		if ( m_pssSearch ) { m_pssSearch->bCancel = true; }
	}

	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeDebugPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_sSelEntry = m_sSelRow = m_sSelCandidate = m_sSelSymbol = SIZE_MAX;
		m_vShown.clear();
		m_vSummary.clear();
		m_vCandidates.clear();
		m_vLog.clear();
		m_vTypeChoices.clear();
		m_ui32TypeFilter = 0xFFFFFFFF;
		m_swsMessage.clear();
		m_swsSymbolMessage.clear();
		if ( m_pssSearch ) {
			m_pssSearch->bCancel = true;
			m_pssSearch.reset();
		}
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptList && !CreateChildren() ) { return false; }
			m_diDebug.Load( (*m_ppoPeObject) );
			if ( m_diDebug.Present() ) {
				uint64_t ui64Off = 0;
				const bool bFile = m_diDebug.DirectoryOffset( ui64Off );
				m_vSummary.push_back( { _DEC_WS_C72EEBE5_Directory_RVA_, CPeFormat::Hex( m_diDebug.DirectoryRva(), 8 ) } );
				m_vSummary.push_back( { _DEC_WS_A4A30FDE_File_offset_, bFile ? CPeFormat::Hex( ui64Off, 8 ) : CPeFormat::Dash() } );
				m_vSummary.push_back( { _DEC_WS_785F5159_Size_, CPeFormat::Dec( m_diDebug.DirectorySize() ) + _DEC_WS_5259A5D4__B__ + CPeFormat::Hex( m_diDebug.DirectorySize(), 1 ) + _DEC_WS_90B077E1__ } );
				m_vSummary.push_back( { _DEC_WS_065B9AE5_Entries_, CPeFormat::Dec( m_diDebug.Entries().size() ) } );
				const std::wstring wsSect = m_diDebug.SectionName( m_diDebug.DirectorySection() );
				m_vSummary.push_back( { _DEC_WS_DDE0D8FA_Section_, wsSect.size() ? CSecureWString( wsSect ) : CPeFormat::Dash() } );
			}
			std::set<uint32_t> sTypes;
			for ( auto & aEntry : m_diDebug.Entries() ) { sTypes.insert( aEntry.iddDir.Type ); }
			m_vTypeChoices.assign( sTypes.begin(), sTypes.end() );
			if ( m_pwType ) {
				::SendMessageW( m_pwType->Wnd(), CB_RESETCONTENT, 0, 0 );
				std::vector<CSecureWString> vItems = { _DEC_WS_7C0CEB94_All_types };
				for ( uint32_t ui32Type : m_vTypeChoices ) {
					CSecureWString swsName;
					switch ( ui32Type ) {
						case D::MX_DT_CODEVIEW : { swsName = _DEC_WS_02F248B6_CodeView; break; }
						case D::MX_DT_POGO : { swsName = _DEC_WS_C8D49F80_POGO; break; }
						case D::MX_DT_REPRO : { swsName = _DEC_WS_2A698EDE_REPRO; break; }
						case D::MX_DT_PDB_CHECKSUM : { swsName = _DEC_WS_7BBAC195_PDB_Checksum; break; }
						case D::MX_DT_EX_DLLCHARACTERISTICS : { swsName = _DEC_WS_DB441A54_Extended_DLL_Characteristics; break; }
						case D::MX_DT_EMBEDDED_PORTABLE_PDB : { swsName = _DEC_WS_49D0D3B3_Embedded_Portable_PDB; break; }
						case D::MX_DT_VC_FEATURE : { swsName = _DEC_WS_04EF5069_VC_Feature; break; }
						default : { swsName = CSecureWString( D::TypeName( ui32Type ) ); }
					}
					vItems.push_back( swsName );
				}
				for ( auto & aItem : vItems ) { ::SendMessageW( m_pwType->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
				::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, 0, 0 );
			}
			m_pssSymbols = M::Instance().Find( m_ppoPeObject->GetPath() );
			if ( m_diDebug.Entries().size() ) { m_sSelEntry = 0; }
			ApplyFilter();
			FillSymbols();
			FillCandidates();
			UpdateSymbolChecks();
			UpdateInspector();
			if ( !m_pssSymbols && M::Instance().Settings().bAutoLoad && m_diDebug.CodeViewEntry() ) { FindSymbols( M::MX_SS_LOCAL, true ); }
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
	void CPeDebugPage::SymbolsChanged( const std::wstring &_wsImagePath ) {
		if ( !m_ppoPeObject || M::Key( _wsImagePath ) != M::Key( m_ppoPeObject->GetPath() ) ) { return; }
		try {
			m_pssSymbols = M::Instance().Find( m_ppoPeObject->GetPath() );
			m_sSelSymbol = SIZE_MAX;
			FillSymbols();
			FillCandidates();
			UpdateSymbolChecks();
			UpdateInspector();
		}
		catch ( ... ) {}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selected record.
	 **/
	CSecureWString CPeDebugPage::StatusText() const {
		if ( m_sSelEntry >= m_diDebug.Entries().size() ) { return CSecureWString(); }
		const D::MX_ENTRY & eEntry = m_diDebug.Entries()[m_sSelEntry];
		CSecureWString swsRet = _DEC_WS_BEEE9AD2_Entry_ + IndexText( m_sSelEntry ) + CPeFormat::Dot() + CSecureWString( D::TypeName( eEntry.iddDir.Type ) );
		if ( eEntry.wsDescription.size() ) { swsRet += CPeFormat::Dot() + CSecureWString( eEntry.wsDescription ); }
		if ( m_pssSymbols ) { swsRet += CPeFormat::Dot() + _DEC_WS_8469C7D4_Symbols_loaded; }
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary and the shown records.
	 **/
	CSecureWString CPeDebugPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_8F1EEB0B_Debug_Information;
		AppendCrLf( swsRet );
		for ( auto & aPart : m_vSummary ) {
			swsRet += aPart.first + _DEC_WS_E96CCF45__ + aPart.second;
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		const CSecureWString swsTitles[7] = { _DEC_WS_70659EFF__, _DEC_WS_2CECF817_Type, _DEC_WS_57F28B54_Size, _DEC_WS_CBB95828_Data_Address, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_EB78CFF1_Description, _DEC_WS_7CAC602A_Status };
		for ( size_t I = 0; I < 7; ++I ) {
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
	bool CPeDebugPage::CreateChildren() {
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
		auto fItems = [&]( CWidget * _pwCombo, const std::vector<CSecureWString> &_vItems, uint32_t _ui32Sel ) {
			for ( const auto & aItem : _vItems ) { ::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
			::SendMessageW( _pwCombo->Wnd(), CB_SETCURSEL, _ui32Sel, 0 );
		};
		auto fButton = [&]( WORD _wId, const CSecureWString &_swsText ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_BUTTON, _wId, BS_PUSHBUTTON, 0 );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
			return pwRet;
		};
		auto fColumns = [&]( CPeTable * _ptTable, const std::vector<CSecureWString> &_vTitles, const std::vector<int> &_vWidths, size_t _sStretch, const std::vector<size_t> &_vMono ) {
			std::vector<CPeTable::MX_COLUMN> vColumns( _vTitles.size() );
			for ( size_t I = 0; I < vColumns.size(); ++I ) {
				vColumns[I].swsTitle = _vTitles[I];
				vColumns[I].iWidth = I < _vWidths.size() ? _vWidths[I] : 100;
				vColumns[I].bMono = std::find( _vMono.begin(), _vMono.end(), I ) != _vMono.end();
			}
			if ( _sStretch < vColumns.size() ) { vColumns[_sStretch].bStretch = true; }
			_ptTable->SetColumns( vColumns );
		};

		m_pwDirectoryInHex = fButton( MX_CI_DIRECTORY_IN_HEX, _DEC_WS_385FA715_Directory_in_Hex );
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwType = fNative( LSW_LT_COMBOBOX, MX_CI_TYPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwLocation = fNative( LSW_LT_COMBOBOX, MX_CI_LOCATION, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwDirectoryInHex || !m_pwFilter || !m_pwType || !m_pwLocation || !m_pwAddresses ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_610F79CB_Filter_debug_records + Ellipsis();
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		fItems( m_pwType, { _DEC_WS_7C0CEB94_All_types }, 0 );
		fItems( m_pwLocation, { _DEC_WS_A64B761E_All_locations, _DEC_WS_1310F57A_Mapped_data, _DEC_WS_3C2803BA_File_only_data, _DEC_WS_C615C62D_No_payload }, m_ui32Location );
		fItems( m_pwAddresses, { _DEC_WS_7D43A818_RVA, _DEC_WS_6CA0D601_Preferred_VA }, m_ui32AddressMode );

		m_ptList = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_LIST, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptList ) { return false; }
		m_ptList->SetSortable( true );
		m_ptList->SetMultiSelect( true );
		m_ptList->SetEmptyText( _DEC_WS_CC6742DC_No_debug_records_match_ );
		m_ptList->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			m_sSelRow = SIZE_MAX;
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptList->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( !m_fOnAction || size_t( _ui32Id ) >= m_diDebug.Entries().size() ) { return; }
			const D::MX_ENTRY & eEntry = m_diDebug.Entries()[_ui32Id];
			if ( eEntry.bPayloadFile && eEntry.iddDir.SizeOfData ) { m_fOnAction( MX_A_DATA_IN_HEX, eEntry.ui64PayloadOffset, eEntry.iddDir.SizeOfData ); }
			else if ( eEntry.bRecordFile ) { m_fOnAction( MX_A_RECORD_IN_HEX, eEntry.ui64RecordOffset, D::MX_ENTRY_SIZE ); }
		} );
		m_ptList->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ListMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_EBD68EFE_Record_in_Hex, _DEC_WS_DC963DBB_Data_in_Hex, _DEC_WS_6DEB6E47_Extract_Data + Ellipsis() };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fButton( WORD( MX_CI_RECORD_IN_HEX + I ), swsButtons[I] );
			if ( !m_pwButtons[I] ) { return false; }
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_B250C98F_Record_Details, _DEC_WS_2337AD96_Decoded_Data, _DEC_WS_A0740DF7_Symbol_Files, _DEC_WS_E2FA0531_Symbol_Browser, _DEC_WS_3EF5AD3F_Raw_Bytes, _DEC_WS_59F158BE_Validation } );
		m_ptsTabs->SetSelected( MX_IT_DECODED, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_ptDecoded = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_DECODED_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		m_pddDiagram = new( std::nothrow ) CPeDebugDiagram( ChildLayout( MX_CI_DIAGRAM ), this );
		m_ptCandidates = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CANDIDATES, WS_TABSTOP | WS_VSCROLL ), this );
		m_ptSymbols = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_SYMBOLS, WS_TABSTOP | WS_VSCROLL ), this );
		m_ptChecks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CHECKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ppgLeft || !m_ppgRight || !m_ptDecoded || !m_pddDiagram || !m_ptCandidates || !m_ptSymbols || !m_ptChecks ) { return false; }
		m_pwLocate = fButton( MX_CI_LOCATE, _DEC_WS_7D68C530_Locate_Symbol_File + Ellipsis() );
		m_pwRangeButtons[0] = fButton( MX_CI_RANGE_IN_HEX, _DEC_WS_0B4386FD_Range_in_Hex );
		m_pwRangeButtons[1] = fButton( MX_CI_DISASSEMBLE_RANGE, _DEC_WS_EB8FE053_Disassemble_Range );
		m_pwSource = fNative( LSW_LT_COMBOBOX, MX_CI_SOURCE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwSymbolButtons[0] = fButton( MX_CI_FIND_SYMBOLS, _DEC_WS_35975198_Find_Symbols );
		m_pwSymbolButtons[1] = fButton( MX_CI_LOAD_SELECTED, _DEC_WS_BDDFF043_Load_Selected );
		m_pwSymbolButtons[2] = fButton( MX_CI_UNLOAD, _DEC_WS_23FC3F79_Unload_Symbols );
		m_pwSymbolButtons[3] = fButton( MX_CI_ADD_FILE, _DEC_WS_84C1C773_Examine_File + Ellipsis() );
		m_pwSymbolFilter = fNative( LSW_LT_EDIT, MX_CI_SYMBOL_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwKind = fNative( LSW_LT_COMBOBOX, MX_CI_KIND, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwBrowserButtons[0] = fButton( MX_CI_SYMBOL_IN_HEX, _DEC_WS_16B0E923_Symbol_in_Hex );
		m_pwBrowserButtons[1] = fButton( MX_CI_DISASSEMBLE_SYMBOL, _DEC_WS_11D2C739_Disassemble_Symbol );
		m_pwScope = fNative( LSW_LT_COMBOBOX, MX_CI_SCOPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwLocate || !m_pwRangeButtons[0] || !m_pwRangeButtons[1] || !m_pwSource || !m_pwSymbolButtons[0] || !m_pwSymbolButtons[1] || !m_pwSymbolButtons[2] || !m_pwSymbolButtons[3] ||
			!m_pwSymbolFilter || !m_pwKind || !m_pwBrowserButtons[0] || !m_pwBrowserButtons[1] || !m_pwScope ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_D007C104_Filter_symbols + Ellipsis();
			::SendMessageW( m_pwSymbolFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		fItems( m_pwSource, { _DEC_WS_BF3F9FB1_Local_folders___cache, _DEC_WS_758C7453_Recorded_build_path, _DEC_WS_AD0D0A53_Configured_servers, _DEC_WS_F15CC5CA_All_configured_sources }, m_ui32Sources );
		fItems( m_pwKind, { _DEC_WS_B6541120_All_symbols, _DEC_WS_C15DAFAF_Functions, _DEC_WS_0DC15C5D_Data, _DEC_WS_3C49E9D3_Public_symbols, _DEC_WS_DE32F3A0_Thunks, _DEC_WS_B27D0727_Labels }, m_ui32Kind );
		fItems( m_pwScope, { _DEC_WS_60873FA6_Header___payload, _DEC_WS_A5700588_Record_header, _DEC_WS_C45DFCD2_Debug_payload }, m_ui32RawScope );

		m_ptDecoded->SetSortable( true );
		m_ptDecoded->SetEmptyText( _DEC_WS_4A4A3B59_No_rows_ );
		m_ptDecoded->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelRow = size_t( _ui32Id );
			UpdateButtons();
		} );
		m_ptDecoded->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelRow = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_RANGE_IN_HEX, nullptr );
		} );
		fColumns( m_ptCandidates, { _DEC_WS_4A430CE7_Candidate, _DEC_WS_58267A45_Source, _DEC_WS_997D5652_Age, _DEC_WS_93E38B92_Identity }, { 320, 140, 60, 170 }, 0, { 2 } );
		m_ptCandidates->SetSortable( false );
		m_ptCandidates->SetEmptyText( _DEC_WS_A87B0444_No_candidates_yet__Choose_a_source_and_click_Find_Symbols_ );
		m_ptCandidates->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelCandidate = size_t( _ui32Id );
			UpdateButtons();
			::InvalidateRect( Wnd(), NULL, FALSE );
		} );
		m_ptCandidates->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				LoadCandidate( size_t( _ui32Id ) );
			}
			catch ( ... ) {}
		} );
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 4 );
			const CSecureWString swsTitles[4] = { _DEC_WS_C2F3561D_Address, _DEC_WS_57F28B54_Size, _DEC_WS_9BF613E7_Kind, _DEC_WS_FE11D138_Name };
			const int iWidths[4] = { 150, 80, 80, 320 };
			for ( size_t I = 0; I < 4; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
			}
			vColumns[0].bMono = vColumns[1].bMono = true;
			vColumns[3].bStretch = vColumns[3].bTextSort = vColumns[2].bTextSort = true;
			m_ptSymbols->SetColumns( vColumns );
		}
		m_ptSymbols->SetSortable( true );
		m_ptSymbols->SetMultiSelect( true );
		m_ptSymbols->SetEmptyText( _DEC_WS_C1C88A1F_No_symbols_are_loaded__Use_the_Symbol_Files_tab_to_find_and_load_the_matching_PDB_ );
		m_ptSymbols->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelSymbol = size_t( _ui32Id );
			UpdateButtons();
		} );
		m_ptSymbols->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelSymbol = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_SYMBOL_IN_HEX, nullptr );
		} );
		fColumns( m_ptChecks, { _DEC_WS_FD4F8317_Check, _DEC_WS_14C6C425_Result, _DEC_WS_BD9B3216_Details }, { 210, 110, 380 }, 2, {} );
		m_ptChecks->SetSortable( false );
		m_ptChecks->SetEmptyText( _DEC_WS_7F98D2B8_Nothing_to_check_ );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeDebugPage::Layout() {
		if ( !m_ptList || !m_pwFilter || !m_pwType || !m_pwLocation || !m_pwAddresses || !m_pwDirectoryInHex || !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_ptDecoded ||
			!m_pddDiagram || !m_ptCandidates || !m_ptSymbols || !m_ptChecks || !m_pwLocate || !m_pwSource || !m_pwSymbolFilter || !m_pwKind || !m_pwScope ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const bool bPresent = m_diDebug.Present();
		int iLabelW[4] = {};
		int iBottom = Scale( 80 );
		int iTabLabelW[3] = {};
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iLabelW[0] = TextWidth( hDc, _DEC_WS_97F15F00_Type_.c_str(), MX_F_NORMAL );
				iLabelW[1] = TextWidth( hDc, _DEC_WS_9A17312D_Location_.c_str(), MX_F_NORMAL );
				iLabelW[2] = TextWidth( hDc, _DEC_WS_77CAA9B0_Address_.c_str(), MX_F_NORMAL );
				iTabLabelW[0] = TextWidth( hDc, _DEC_WS_12E0A55A_Source_.c_str(), MX_F_NORMAL );
				iTabLabelW[1] = TextWidth( hDc, _DEC_WS_2AFBB7F7_Kind_.c_str(), MX_F_NORMAL );
				iTabLabelW[2] = TextWidth( hDc, _DEC_WS_0C781F32_Scope_.c_str(), MX_F_NORMAL );
				iBottom = SummaryBottom( hDc, false );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		m_iCardsTop = iBottom + Scale( 14 );
		int iY = m_iCardsTop;
		HDWP hDwp = ::BeginDeferWindowPos( 48 );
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
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 240 );
		{
			const int iW = ButtonWidth( m_pwDirectoryInHex );
			const int iTitleH = FontHeight( MX_F_TITLE );
			fPlace( m_pwDirectoryInHex, iMargin + iWidth - iW, Scale( 20 ) + (iTitleH - iButtonH) / 2, iW, iButtonH );
			fShow( m_pwDirectoryInHex, bPresent );
			uint64_t ui64Off = 0;
			::EnableWindow( m_pwDirectoryInHex->Wnd(), (bPresent && m_diDebug.DirectoryOffset( ui64Off )) ? TRUE : FALSE );
		}
		const size_t sTab = bPresent ? m_ptsTabs->Selected() : SIZE_MAX;
		const D::MX_ENTRY * peEntry = m_sSelEntry < m_diDebug.Entries().size() ? &m_diDebug.Entries()[m_sSelEntry] : nullptr;
		const bool bCodeView = peEntry && peEntry->iddDir.Type == D::MX_DT_CODEVIEW && (peEntry->cvCodeView.ui32Format == D::MX_CV_RSDS || peEntry->cvCodeView.ui32Format == D::MX_CV_NB10 || peEntry->cvCodeView.ui32Format == D::MX_CV_PORTABLE);
		const bool bRightPanel = peEntry && (bCodeView || (peEntry->iddDir.Type == D::MX_DT_PDB_CHECKSUM && peEntry->cChecksum.bValid) || peEntry->iddDir.Type == D::MX_DT_EMBEDDED_PORTABLE_PDB);
		const bool bTable = peEntry && peEntry->tTable.vColumns.size();
		bool bRanges = false;
		if ( bTable ) {
			for ( auto & aRow : peEntry->tTable.vRows ) {
				if ( aRow.bRange ) {
					bRanges = true;
					break;
				}
			}
		}
		const bool bDiagram = bCodeView && !peEntry->bInvalid;
		CWidget * pwMain[] = { m_pwFilter, m_pwType, m_pwLocation, m_pwAddresses, m_ptList, m_pwButtons[0], m_pwButtons[1], m_pwButtons[2], m_ptsTabs };
		for ( auto aControl : pwMain ) { fShow( aControl, bPresent ); }
		fShow( m_ppgLeft, sTab == MX_IT_DETAILS || sTab == MX_IT_DECODED );
		fShow( m_ppgRight, sTab == MX_IT_DETAILS || (sTab == MX_IT_DECODED && bRightPanel) );
		fShow( m_pwLocate, sTab == MX_IT_DECODED && bRightPanel && peEntry->iddDir.Type != D::MX_DT_EMBEDDED_PORTABLE_PDB );
		fShow( m_ptDecoded, sTab == MX_IT_DECODED && bTable );
		fShow( m_pwRangeButtons[0], sTab == MX_IT_DECODED && bRanges );
		fShow( m_pwRangeButtons[1], sTab == MX_IT_DECODED && bRanges );
		fShow( m_pddDiagram, (sTab == MX_IT_DECODED && bDiagram) || sTab == MX_IT_RAW );
		fShow( m_pwSource, sTab == MX_IT_FILES );
		for ( auto aButton : m_pwSymbolButtons ) { fShow( aButton, sTab == MX_IT_FILES ); }
		fShow( m_ptCandidates, sTab == MX_IT_FILES );
		fShow( m_pwSymbolFilter, sTab == MX_IT_BROWSER );
		fShow( m_pwKind, sTab == MX_IT_BROWSER );
		fShow( m_ptSymbols, sTab == MX_IT_BROWSER );
		for ( auto aButton : m_pwBrowserButtons ) { fShow( aButton, sTab == MX_IT_BROWSER ); }
		fShow( m_pwScope, sTab == MX_IT_RAW );
		fShow( m_ptChecks, sTab == MX_IT_VALIDATION );
		m_rIdentityCard = m_rDiagramCard = LSW_RECT();
		if ( !bPresent ) {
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
			const int iRow = iY + iPad;
			const int iRight = iMargin + iWidth - iPad;
			const int iTypeW = Scale( 190 ), iLocW = Scale( 140 ), iAddrW = Scale( 120 );
			int iX = iRight - iAddrW;
			fPlace( m_pwAddresses, iX, iRow, iAddrW, iDrop );
			iX -= Scale( 8 ) + iLabelW[2];
			m_ptLabels[2] = { iX, iRow };
			iX -= Scale( 14 ) + iLocW;
			fPlace( m_pwLocation, iX, iRow, iLocW, iDrop );
			iX -= Scale( 8 ) + iLabelW[1];
			m_ptLabels[1] = { iX, iRow };
			iX -= Scale( 14 ) + iTypeW;
			fPlace( m_pwType, iX, iRow, iTypeW, iDrop );
			iX -= Scale( 8 ) + iLabelW[0];
			m_ptLabels[0] = { iX, iRow };
			fPlace( m_pwFilter, iMargin + iPad, iRow, std::max( iX - Scale( 14 ) - (iMargin + iPad), Scale( 100 ) ), m_iCtrlH );
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + m_iCtrlH + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}
		{
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			const int iListH = CPeTable::HeightForRows( std::clamp<size_t>( m_vShown.size(), 4, 12 ) );
			fPlace( m_ptList, iMargin + 1, iY + 1, iWidth - 2, iListH );
			m_iListFootY = iY + 1 + iListH;
			m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iListFootY + iFootH );
			iY = m_rListCard.bottom + iGap;
		}
		{
			const int iInner = iWidth - iPad * 2;
			const int iLeft = iMargin + iPad;
			m_iInspectorHeadY = iY + iPad;
			{
				int iX = iMargin + iWidth - iPad;
				for ( size_t I = std::size( m_pwButtons ); I-- > 0; ) {
					const int iW = ButtonWidth( m_pwButtons[I] );
					iX -= iW;
					fPlace( m_pwButtons[I], iX, m_iInspectorHeadY, iW, iButtonH );
					iX -= Scale( 8 );
				}
			}
			const int iTabsTop = m_iInspectorHeadY + iButtonH + Scale( 10 );
			fPlace( m_ptsTabs, iLeft, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
			m_iContentTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
			int iContentBottom = m_iContentTop;
			const int iColGap = Scale( 24 );
			const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
			if ( sTab == MX_IT_DETAILS ) {
				const bool bTwo = iInner >= Scale( 640 );
				const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
				m_iGridTitleY = m_iContentTop;
				const int iTop = m_iContentTop + iTitleH;
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iLeft, iTop, iColW, iLeftH );
				m_iRightColX = bTwo ? iLeft + iColW + iColGap : iLeft;
				const int iRightY = bTwo ? iTop : iTop + iLeftH + Scale( 14 ) + iTitleH;
				const int iRightH = std::max( m_ppgRight->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgRight, m_iRightColX, iRightY, iColW, iRightH );
				iContentBottom = std::max( iTop + iLeftH, iRightY + iRightH );
			}
			else if ( sTab == MX_IT_DECODED ) {
				m_iGridTitleY = m_iContentTop;
				const int iTop = m_iContentTop + iTitleH;
				const bool bTwo = bRightPanel && iInner >= Scale( 640 );
				const int iLeftW = bRightPanel ? (bTwo ? (iInner - iColGap) * 3 / 5 : iInner) : std::min( iInner, Scale( 820 ) );
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iLeftW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iLeft, iTop, iLeftW, iLeftH );
				int iColBottom = iTop + iLeftH;
				if ( bRightPanel ) {
					const int iRightW = bTwo ? iInner - iLeftW - iColGap : iInner;
					m_iRightColX = bTwo ? iLeft + iLeftW + iColGap : iLeft;
					const int iRightY = bTwo ? iTop : iTop + iLeftH + Scale( 14 ) + iTitleH;
					const int iRightH = std::max( m_ppgRight->PreferredHeight( iRightW ), Scale( 24 ) );
					fPlace( m_ppgRight, m_iRightColX, iRightY, iRightW, iRightH );
					int iRightBottom = iRightY + iRightH;
					if ( peEntry->iddDir.Type != D::MX_DT_EMBEDDED_PORTABLE_PDB ) {
						fPlace( m_pwLocate, m_iRightColX, iRightBottom + Scale( 8 ), ButtonWidth( m_pwLocate ), iButtonH );
						iRightBottom += Scale( 8 ) + iButtonH;
					}
					iColBottom = std::max( iColBottom, iRightBottom );
				}
				int iNext = iColBottom + Scale( 16 );
				if ( bTable ) {
					m_iTableTitleY = iNext;
					int iRowY = iNext + iTitleH;
					if ( bRanges ) {
						int iX = iLeft;
						for ( auto aButton : m_pwRangeButtons ) {
							const int iW = ButtonWidth( aButton );
							fPlace( aButton, iX, iRowY, iW, iButtonH );
							iX += iW + Scale( 8 );
						}
						iRowY += iButtonH + Scale( 8 );
					}
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptDecoded->RowCount(), 3, 14 ) );
					fPlace( m_ptDecoded, iLeft, iRowY, iInner, iTableH );
					m_iNoteY = iRowY + iTableH + Scale( 6 );
					iNext = m_iNoteY + FontHeight( MX_F_SMALL ) * 2 + Scale( 14 );
				}
				if ( bDiagram ) {
					const int iCardPad = Scale( 16 );
					const int iCardW = std::min( iInner, Scale( 820 ) );
					const int iDiagW = iCardW - iCardPad * 2;
					const int iDiagH = m_pddDiagram->PreferredHeight( iDiagW );
					fPlace( m_pddDiagram, iLeft + iCardPad, iNext + iCardPad, iDiagW, iDiagH );
					m_rDiagramCard = LSW_RECT( iLeft, iNext, iLeft + iCardW, iNext + iCardPad * 2 + iDiagH );
					iNext = m_rDiagramCard.bottom + Scale( 8 );
				}
				iContentBottom = iNext - Scale( 8 );
			}
			else if ( sTab == MX_IT_FILES ) {
				const int iLines = 4;
				m_rIdentityCard = LSW_RECT( iLeft, m_iContentTop, iLeft + iInner, m_iContentTop + Scale( 14 ) * 2 + FontHeight( MX_F_BOLD ) + (FontHeight( MX_F_NORMAL ) + Scale( 4 )) * iLines );
				const int iRow = m_rIdentityCard.bottom + Scale( 12 );
				m_ptTabLabel = { iLeft, iRow };
				fPlace( m_pwSource, iLeft + iTabLabelW[0] + Scale( 8 ), iRow, Scale( 190 ), iDrop );
				int iX = iLeft + iTabLabelW[0] + Scale( 8 ) + Scale( 190 ) + Scale( 12 );
				int iRowY = iRow + (m_iCtrlH - iButtonH) / 2;
				for ( auto aButton : m_pwSymbolButtons ) {
					const int iW = ButtonWidth( aButton );
					if ( iX + iW > iLeft + iInner ) {
						iX = iLeft;
						iRowY += iButtonH + Scale( 6 );
					}
					fPlace( aButton, iX, iRowY, iW, iButtonH );
					iX += iW + Scale( 8 );
				}
				const int iTableTop = std::max( iRow + m_iCtrlH, iRowY + iButtonH ) + Scale( 10 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptCandidates->RowCount(), 3, 8 ) );
				fPlace( m_ptCandidates, iLeft, iTableTop, iInner, iTableH );
				m_iNoteY = iTableTop + iTableH + Scale( 8 );
				iContentBottom = m_iNoteY + (FontHeight( MX_F_SMALL ) + Scale( 3 )) * 7;
			}
			else if ( sTab == MX_IT_BROWSER ) {
				const int iRow = m_iContentTop;
				const int iKindW = Scale( 150 );
				int iX = iLeft + iInner;
				for ( size_t I = std::size( m_pwBrowserButtons ); I-- > 0; ) {
					const int iW = ButtonWidth( m_pwBrowserButtons[I] );
					iX -= iW;
					fPlace( m_pwBrowserButtons[I], iX, iRow + (m_iCtrlH - iButtonH) / 2, iW, iButtonH );
					iX -= Scale( 8 );
				}
				iX -= Scale( 8 ) + iKindW;
				fPlace( m_pwKind, iX, iRow, iKindW, iDrop );
				iX -= Scale( 8 ) + iTabLabelW[1];
				m_ptTabLabel = { iX, iRow };
				fPlace( m_pwSymbolFilter, iLeft, iRow, std::max( iX - Scale( 14 ) - iLeft, Scale( 120 ) ), m_iCtrlH );
				const int iTableTop = iRow + std::max( m_iCtrlH, iButtonH ) + Scale( 10 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptSymbols->RowCount(), 4, 16 ) );
				fPlace( m_ptSymbols, iLeft, iTableTop, iInner, iTableH );
				m_iNoteY = iTableTop + iTableH + Scale( 6 );
				iContentBottom = m_iNoteY + FontHeight( MX_F_SMALL ) * 2 + Scale( 4 );
			}
			else if ( sTab == MX_IT_RAW ) {
				m_ptTabLabel = { iLeft, m_iContentTop };
				fPlace( m_pwScope, iLeft + iTabLabelW[2] + Scale( 8 ), m_iContentTop, Scale( 170 ), iDrop );
				const int iDiagTop = m_iContentTop + m_iCtrlH + Scale( 12 );
				const int iW = std::min( iInner, Scale( 900 ) );
				const int iH = m_pddDiagram->PreferredHeight( iW );
				fPlace( m_pddDiagram, iLeft, iDiagTop, iW, iH );
				iContentBottom = iDiagTop + iH;
			}
			else {
				const int iH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptChecks->RowCount(), 3, 18 ) );
				fPlace( m_ptChecks, iLeft, m_iContentTop, iInner, iH );
				iContentBottom = m_iContentTop + iH;
			}
			m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iContentBottom + iPad );
			iY = m_rInspectorCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Applies the filters and fills the list.
	 **/
	void CPeDebugPage::ApplyFilter() {
		m_vShown.clear();
		bool bSelShown = false;
		for ( size_t I = 0; I < m_diDebug.Entries().size(); ++I ) {
			if ( !Matches( I ) ) { continue; }
			m_vShown.push_back( I );
			if ( I == m_sSelEntry ) { bSelShown = true; }
		}
		if ( !bSelShown ) {
			m_sSelEntry = m_vShown.size() ? m_vShown[0] : SIZE_MAX;
			m_sSelRow = SIZE_MAX;
		}
		FillList();
	}

	/**
	 * Fills the list from m_vShown.
	 **/
	void CPeDebugPage::FillList() {
		if ( !m_ptList ) { return; }
		const MX_COLORS & cColors = Colors();
		if ( m_ui32ColumnsMode != m_ui32AddressMode ) {
			m_ui32ColumnsMode = m_ui32AddressMode;
			const size_t sSortCol = m_ptList->SortColumn();
			const bool bDesc = m_ptList->SortDescending();
			const bool bWide = m_ui32AddressMode == MX_AM_PREFERRED_VA && m_diDebug.Is64();
			std::vector<CPeTable::MX_COLUMN> vColumns( 7 );
			const CSecureWString swsTitles[7] = { _DEC_WS_70659EFF__, _DEC_WS_2CECF817_Type, _DEC_WS_57F28B54_Size, m_ui32AddressMode == MX_AM_RVA ? _DEC_WS_FB26C8B3_Data_Address__RVA_ : _DEC_WS_BC0D6370_Data_Address__VA_, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_EB78CFF1_Description, _DEC_WS_7CAC602A_Status };
			const int iWidths[7] = { 40, 190, 64, bWide ? 160 : 130, 100, 260, 100 };
			for ( size_t I = 0; I < 7; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
			}
			vColumns[3].bMono = vColumns[4].bMono = true;
			vColumns[5].bStretch = true;
			vColumns[1].bTextSort = vColumns[5].bTextSort = true;
			m_ptList->SetColumns( vColumns );
			if ( sSortCol < 7 ) { m_ptList->SetSort( sSortCol, bDesc ); }
		}
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sIdx : m_vShown ) {
			const D::MX_ENTRY & eEntry = m_diDebug.Entries()[sIdx];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sIdx );
			rRow.vCells = EntryCells( sIdx );
			rRow.vSortKeys = { sIdx, 0, eEntry.iddDir.SizeOfData, eEntry.iddDir.AddressOfRawData ? eEntry.iddDir.AddressOfRawData : ~0ULL, eEntry.iddDir.PointerToRawData ? eEntry.iddDir.PointerToRawData : ~0ULL, 0, eEntry.ui32Status };
			rRow.vColors = { cColors.crSubtle, CLR_INVALID, CLR_INVALID, eEntry.iddDir.AddressOfRawData ? CLR_INVALID : cColors.crSubtle, eEntry.iddDir.PointerToRawData ? CLR_INVALID : cColors.crSubtle, CLR_INVALID, StatusColor( eEntry.ui32Status ) };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptList->SetRows( vRows );
		if ( m_sSelEntry != SIZE_MAX ) { m_ptList->SetSelectedId( uint32_t( m_sSelEntry ), false ); }
	}

	/**
	 * Fills the inspector for the selected record.
	 **/
	void CPeDebugPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_ptDecoded || !m_pddDiagram || !m_ptChecks ) { return; }
		const MX_COLORS & cColors = Colors();
		const size_t sTab = m_ptsTabs->Selected();
		UpdateButtons();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fNote = []( const std::vector<std::wstring> &_vLines ) {
			CSecureWString swsRet;
			for ( auto & aLine : _vLines ) {
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += CSecureWString( aLine );
			}
			return swsRet;
		};
		const D::MX_ENTRY * peEntry = m_sSelEntry < m_diDebug.Entries().size() ? &m_diDebug.Entries()[m_sSelEntry] : nullptr;

		if ( sTab == MX_IT_VALIDATION ) {
			std::vector<CPeTable::MX_ROW> vRows;
			for ( uint32_t I = 0; I < D::MX_C_TOTAL; ++I ) {
				const D::MX_CHECK & cCheck = m_diDebug.Check( I );
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				CSecureWString swsResult;
				COLORREF crResult = cColors.crSubtle;
				switch ( cCheck.ui32Result ) {
					case D::MX_R_PASS : { swsResult = CheckMark() + _DEC_WS_48E57C1F__Pass; crResult = cColors.crGood; break; }
					case D::MX_R_INFO : { swsResult = _DEC_WS_6F8F552A_Note; break; }
					case D::MX_R_WARNING : { swsResult = CautionMark() + _DEC_WS_8ECBC71B__Warning; crResult = cColors.crWarning; break; }
					case D::MX_R_FAIL : { swsResult = CrossMark() + _DEC_WS_00B28372__Fail; crResult = cColors.crBad; break; }
					default : { swsResult = _DEC_WS_303A9740_Not_applicable; }
				}
				rRow.vCells = { CSecureWString( D::CheckName( I ) ), swsResult, CSecureWString( cCheck.wsDetails ) };
				rRow.vColors = { CLR_INVALID, crResult, CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptChecks->SetRows( vRows );
			return;
		}

		if ( sTab == MX_IT_RAW ) {
			CPeDebugDiagram::MX_DATA dRaw;
			if ( !peEntry ) { dRaw.swsMessage = _DEC_WS_31487A7B_Select_a_record_; }
			else {
				dRaw.bValid = true;
				if ( m_ui32RawScope != MX_RS_PAYLOAD ) {
					CPeDebugDiagram::MX_REGION rHead;
					rHead.swsTitle = _DEC_WS_0D3D8537_IMAGE_DEBUG_DIRECTORY;
					rHead.swsNote = _DEC_WS_BEEE9AD2_Entry_ + IndexText( m_sSelEntry ) + CPeFormat::Dot() + (peEntry->bRecordFile ? (_DEC_WS_41F02D5C_file_offset_ + CPeFormat::Hex( peEntry->ui64RecordOffset, 8 )) : (_DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( peEntry->ui32RecordRva, 8 ))) +
						CPeFormat::Dot() + _DEC_WS_4951D1B9_28_bytes;
					rHead.ui64Base = peEntry->bRecordFile ? peEntry->ui64RecordOffset : peEntry->ui32RecordRva;
					rHead.vBytes.assign( peEntry->ui8Header, peEntry->ui8Header + D::MX_ENTRY_SIZE );
					const std::wstring wsFields[8] = { _DEC_WS_F8F28FC8_Characteristics, _DEC_WS_52BE8619_TimeDateStamp, _DEC_WS_02E44089_MajorVersion, _DEC_WS_B1CC01B6_MinorVersion, _DEC_WS_2CECF817_Type, _DEC_WS_618E35CD_SizeOfData, _DEC_WS_26432A27_AddressOfRawData, _DEC_WS_26594F0E_PointerToRawData };
					const uint32_t ui32Off[8] = { 0, 4, 8, 10, 12, 16, 20, 24 };
					const uint32_t ui32Size[8] = { 4, 4, 2, 2, 4, 4, 4, 4 };
					const uint32_t ui32Kinds[8] = { D::MX_SK_PADDING, D::MX_SK_GUID, D::MX_SK_AGE, D::MX_SK_AGE, D::MX_SK_SIGNATURE, D::MX_SK_SIZE, D::MX_SK_ADDRESS, D::MX_SK_HEADER };
					for ( size_t I = 0; I < 8; ++I ) {
						D::MX_SEGMENT sSeg;
						sSeg.ui32Start = ui32Off[I];
						sSeg.ui32Size = ui32Size[I];
						sSeg.ui32Kind = ui32Kinds[I];
						sSeg.wsLabel = wsFields[I];
						rHead.vSegments.push_back( sSeg );
					}
					dRaw.vRegions.push_back( std::move( rHead ) );
				}
				if ( m_ui32RawScope != MX_RS_HEADER ) {
					CPeDebugDiagram::MX_REGION rPay;
					rPay.swsTitle = _DEC_WS_8D915389_Payload;
					const size_t sShow = std::min<size_t>( peEntry->vPayload.size(), 8192 );
					rPay.vBytes.assign( peEntry->vPayload.begin(), peEntry->vPayload.begin() + sShow );
					rPay.ui64Hidden = peEntry->vPayload.size() - sShow;
					rPay.ui64Base = peEntry->bPayloadFile ? peEntry->ui64PayloadOffset : peEntry->iddDir.AddressOfRawData;
					if ( !peEntry->iddDir.SizeOfData ) { rPay.swsNote = _DEC_WS_B4E59F18_No_payload__SizeOfData_is_0_; }
					else {
						rPay.swsNote = (peEntry->bPayloadFile ? (_DEC_WS_41F02D5C_file_offset_ + CPeFormat::Hex( peEntry->ui64PayloadOffset, 8 )) : (_DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( peEntry->iddDir.AddressOfRawData, 8 ))) + CPeFormat::Dot() +
							CPeFormat::Dec( peEntry->iddDir.SizeOfData ) + _DEC_WS_C1D51046__bytes + CPeFormat::Dot() + CSecureWString( D::StorageName( peEntry->ui32Storage ) );
						if ( !peEntry->bPayloadComplete ) { rPay.swsNote += CPeFormat::Dot() + CPeFormat::Dec( peEntry->vPayload.size() ) + _DEC_WS_323CFAD1__bytes_readable; }
					}
					for ( auto & aSeg : peEntry->vSegments ) {
						if ( aSeg.ui32Start >= sShow ) { continue; }
						D::MX_SEGMENT sSeg = aSeg;
						sSeg.ui32Size = uint32_t( std::min<uint64_t>( sSeg.ui32Size, sShow - sSeg.ui32Start ) );
						rPay.vSegments.push_back( sSeg );
					}
					dRaw.vRegions.push_back( std::move( rPay ) );
				}
			}
			m_pddDiagram->SetData( CPeDebugDiagram::MX_M_BYTES, dRaw );
			return;
		}

		if ( sTab == MX_IT_FILES || sTab == MX_IT_BROWSER ) { return; }

		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight;
		if ( peEntry && sTab == MX_IT_DETAILS ) {
			const MX_IMAGE_DEBUG_DIRECTORY & iddDir = peEntry->iddDir;
			CPePropertyGrid::MX_GROUP gRecord;
			fProp( gRecord, _DEC_WS_F8F28FC8_Characteristics, CPeFormat::Hex( iddDir.Characteristics, 8 ) + (iddDir.Characteristics ? _DEC_WS_B7F6444F___reserved__expected_0_ : _DEC_WS_B20F1F27___reserved_), true );
			CSecureWString swsStamp = CPeFormat::Hex( iddDir.TimeDateStamp, 8 );
			if ( m_diDebug.Reproducible() ) { swsStamp += _DEC_WS_6D63908C___hash_derived__reproducible_build_; }
			else if ( !iddDir.TimeDateStamp ) { swsStamp += _DEC_WS_4264876C___not_set_; }
			else { swsStamp += _DEC_WS_E1E89EA7___ + CSecureWString( D::DateText( iddDir.TimeDateStamp ) ) + _DEC_WS_90B077E1__; }
			fProp( gRecord, _DEC_WS_52BE8619_TimeDateStamp, swsStamp, true );
			fProp( gRecord, _DEC_WS_02E44089_MajorVersion, CPeFormat::Hex( iddDir.MajorVersion, 4 ), true );
			fProp( gRecord, _DEC_WS_B1CC01B6_MinorVersion, CPeFormat::Hex( iddDir.MinorVersion, 4 ) + ((iddDir.MajorVersion == 0x0100 && iddDir.MinorVersion == 0x504D) ? _DEC_WS_878F75A2___PM__Portable_PDB_ : CSecureWString()), true );
			fProp( gRecord, _DEC_WS_2CECF817_Type, CSecureWString( D::TypeName( iddDir.Type ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( iddDir.Type ) + _DEC_WS_90B077E1__, true );
			fProp( gRecord, _DEC_WS_618E35CD_SizeOfData, CPeFormat::Dec( iddDir.SizeOfData ) + _DEC_WS_5A7CA795__bytes__ + CPeFormat::Hex( iddDir.SizeOfData, 1 ) + _DEC_WS_90B077E1__, false );
			fProp( gRecord, _DEC_WS_26432A27_AddressOfRawData, CPeFormat::Hex( iddDir.AddressOfRawData, 8 ) + (iddDir.AddressOfRawData ? CSecureWString() : _DEC_WS_625B3CB0___not_mapped_), true );
			fProp( gRecord, _DEC_WS_26594F0E_PointerToRawData, CPeFormat::Hex( iddDir.PointerToRawData, 8 ) + (iddDir.PointerToRawData ? CSecureWString() : _DEC_WS_E418AE64___none_), true );
			if ( peEntry->vProblems.size() ) {
				gRecord.swsNote = fNote( peEntry->vProblems );
				gRecord.crNote = peEntry->bInvalid ? cColors.crBad : cColors.crWarning;
			}
			vLeft.push_back( gRecord );
			CPePropertyGrid::MX_GROUP gStorage;
			fProp( gStorage, _DEC_WS_636DC2CF_Record_RVA, CPeFormat::Hex( peEntry->ui32RecordRva, 8 ), true );
			fProp( gStorage, _DEC_WS_BB65E747_Record_File_Offset, peEntry->bRecordFile ? CPeFormat::Hex( peEntry->ui64RecordOffset, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, peEntry->bRecordFile );
			fProp( gStorage, _DEC_WS_4F5BE249_Record_Size, _DEC_WS_4951D1B9_28_bytes, false );
			const std::wstring wsSect = m_diDebug.SectionName( peEntry->sSection );
			CSecureWString swsSect = wsSect.size() ? CSecureWString( wsSect ) : CSecureWString();
			if ( swsSect.empty() ) { swsSect = peEntry->ui32Storage == D::MX_ST_NONE ? CPeFormat::Dash() : (peEntry->ui32Storage == D::MX_ST_FILE_ONLY ? _DEC_WS_FF275F91_None__overlay_data_after_the_sections_ : _DEC_WS_DFA2AFF1_None); }
			fProp( gStorage, _DEC_WS_22F3FD2C_Payload_Section, swsSect, false );
			fProp( gStorage, _DEC_WS_5BFA9CF7_Payload_Storage, CSecureWString( D::StorageName( peEntry->ui32Storage ) ), false );
			fProp( gStorage, _DEC_WS_0970AF32_Payload_Read, peEntry->iddDir.SizeOfData ? (CPeFormat::Dec( peEntry->vPayload.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( peEntry->iddDir.SizeOfData ) + _DEC_WS_C1D51046__bytes) : _DEC_WS_C295BD59_Nothing_to_read, false );
			fProp( gStorage, _DEC_WS_2727649D_Timestamp, m_diDebug.Reproducible() ? _DEC_WS_194231DD_Hash_derived__not_a_compilation_date__REPRO_record_present_ :
				(iddDir.TimeDateStamp ? (_DEC_WS_F5270ED8_Link_time_ + CSecureWString( D::DateText( iddDir.TimeDateStamp ) )) : _DEC_WS_C5CF792A_Not_set), false );
			fProp( gStorage, _DEC_WS_7CAC602A_Status, StatusLabel( peEntry->ui32Status ), false );
			vRight.push_back( gStorage );
		}
		if ( sTab == MX_IT_DECODED ) {
			std::vector<CPeTable::MX_ROW> vRows;
			CPeDebugDiagram::MX_DATA dLayout;
			if ( peEntry ) {
				CPePropertyGrid::MX_GROUP gDecoded;
				for ( auto & aProp : peEntry->vDecoded ) { fProp( gDecoded, CSecureWString( aProp.wsLabel ), CSecureWString( aProp.wsValue ), aProp.bMono ); }
				if ( gDecoded.vProperties.empty() ) { fProp( gDecoded, _DEC_WS_4D8C7321_Contents, CSecureWString( D::TypeMeaning( peEntry->iddDir.Type ) ), false ); }
				if ( peEntry->vProblems.size() ) {
					gDecoded.swsNote = fNote( peEntry->vProblems );
					gDecoded.crNote = peEntry->bInvalid ? cColors.crBad : cColors.crWarning;
				}
				vLeft.push_back( gDecoded );
				const bool bCodeView = peEntry->iddDir.Type == D::MX_DT_CODEVIEW && (peEntry->cvCodeView.ui32Format == D::MX_CV_RSDS || peEntry->cvCodeView.ui32Format == D::MX_CV_NB10 || peEntry->cvCodeView.ui32Format == D::MX_CV_PORTABLE);
				if ( bCodeView ) {
					const D::MX_CODEVIEW & cvCv = peEntry->cvCodeView;
					CPePropertyGrid::MX_GROUP gRes;
					fProp( gRes, _DEC_WS_2E345C59_Expected_Format, cvCv.ui32Format == D::MX_CV_NB10 ? _DEC_WS_AFD0949D_Native_PDB_2_0 : (cvCv.ui32Format == D::MX_CV_PORTABLE ? _DEC_WS_35B4D827_Portable_PDB : _DEC_WS_5235610C_Native_PDB), false );
					fProp( gRes, _DEC_WS_93E38B92_Identity, cvCv.ui32Format == D::MX_CV_NB10 ? _DEC_WS_4CDBBAA7_Signature___Age : (cvCv.ui32Format == D::MX_CV_PORTABLE ? _DEC_WS_B6DBDA00_GUID___Stamp : _DEC_WS_560CC367_GUID___Age), false );
					const D::MX_ENTRY * peSum = m_diDebug.ChecksumEntry();
					fProp( gRes, _DEC_WS_82774AC6_Checksum_Record, peSum ? (CSecureWString( D::Utf8( peSum->cChecksum.sAlgorithm ) ) + _DEC_WS_FC84CC56__present) : _DEC_WS_DFA2AFF1_None, false );
					CSecureWString swsLoaded = _DEC_WS_FDC15162_Not_loaded;
					if ( m_pssSymbols ) {
						std::wstring wsFile = m_pssSymbols->wsPdbPath;
						const size_t sSlash = wsFile.find_last_of( std::wstring( { L'\\', L'/' } ) );
						if ( sSlash != std::wstring::npos ) { wsFile = wsFile.substr( sSlash + 1 ); }
						swsLoaded = CPeFormat::Dec( m_pssSymbols->vSymbols.size() ) + _DEC_WS_DEBB2FC4__symbols + CPeFormat::Dot() + CSecureWString( wsFile );
					}
					fProp( gRes, _DEC_WS_82EB0300_Loaded_Symbols, swsLoaded, false );
					vRight.push_back( gRes );
					dLayout.bValid = !peEntry->bInvalid;
					auto fBox = [&]( const CSecureWString &_swsTitle, const CSecureWString &_swsSize, const CSecureWString &_swsValue, uint32_t _ui32Kind, uint32_t _ui32Weight ) {
						CPeDebugDiagram::MX_BOX bBox;
						bBox.swsTitle = _swsTitle;
						bBox.swsSize = _swsSize;
						bBox.swsValue = _swsValue;
						bBox.ui32Kind = _ui32Kind;
						bBox.ui32Weight = _ui32Weight;
						dLayout.vBoxes.push_back( bBox );
					};
					if ( cvCv.ui32Format == D::MX_CV_NB10 ) {
						dLayout.swsTitle = _DEC_WS_EA92D0F3_NB10_Record_Layout;
						fBox( _DEC_WS_2C7983E2_Signature, _DEC_WS_B157EFDA_4_bytes, _DEC_WS_C9159EA2_NB10, D::MX_SK_SIGNATURE, 2 );
						fBox( _DEC_WS_5EA6CFE6_Offset, _DEC_WS_B157EFDA_4_bytes, CSecureWString(), D::MX_SK_ADDRESS, 2 );
						fBox( _DEC_WS_3E92C9CE_PDB_Signature, _DEC_WS_B157EFDA_4_bytes, CSecureWString(), D::MX_SK_GUID, 2 );
						fBox( _DEC_WS_997D5652_Age, _DEC_WS_B157EFDA_4_bytes, CSecureWString(), D::MX_SK_AGE, 2 );
						fBox( _DEC_WS_2901ADB5_PDB_path, _DEC_WS_90914DD5_Null_terminated_string, CSecureWString(), D::MX_SK_TEXT, 3 );
						dLayout.swsNote = _DEC_WS_CC323DE8_Fixed_size_header__16_bytes__followed_by_the_variable_length_path_;
					}
					else {
						dLayout.swsTitle = _DEC_WS_BE43E64A_RSDS_Record_Layout;
						fBox( _DEC_WS_2C7983E2_Signature, _DEC_WS_B157EFDA_4_bytes, _DEC_WS_48CD0293_RSDS, D::MX_SK_SIGNATURE, 2 );
						fBox( _DEC_WS_1DFA2206_GUID, _DEC_WS_97E1AD07_16_bytes, CSecureWString(), D::MX_SK_GUID, 4 );
						fBox( _DEC_WS_997D5652_Age, _DEC_WS_B157EFDA_4_bytes, CSecureWString(), D::MX_SK_AGE, 2 );
						fBox( _DEC_WS_2901ADB5_PDB_path, _DEC_WS_90914DD5_Null_terminated_string, CSecureWString(), D::MX_SK_TEXT, 4 );
						dLayout.swsNote = _DEC_WS_882A1761_Fixed_size_header__24_bytes__followed_by_the_variable_length_path_;
					}
				}
				else if ( peEntry->iddDir.Type == D::MX_DT_PDB_CHECKSUM && peEntry->cChecksum.bValid ) {
					CPePropertyGrid::MX_GROUP gVer;
					fProp( gVer, _DEC_WS_5CFC9A46_Payload_Location, CSecureWString( D::StorageName( peEntry->ui32Storage ) ), false );
					CSecureWString swsResult = _DEC_WS_D6ABEA68_Not_verified__find_or_examine_a_candidate_symbol_file;
					COLORREF crResult = cColors.crSubtle;
					for ( auto & aCand : m_vCandidates ) {
						if ( !aCand.bChecksumChecked ) { continue; }
						std::wstring wsFile = aCand.wsPath;
						const size_t sSlash = wsFile.find_last_of( std::wstring( { L'\\', L'/' } ) );
						if ( sSlash != std::wstring::npos ) { wsFile = wsFile.substr( sSlash + 1 ); }
						swsResult = (aCand.bChecksumMatch ? _DEC_WS_3BA8D194_Matches_ : _DEC_WS_08648E54_Does_not_match_) + CSecureWString( wsFile );
						crResult = aCand.bChecksumMatch ? cColors.crGood : cColors.crWarning;
						if ( aCand.bChecksumMatch ) { break; }
					}
					fProp( gVer, _DEC_WS_42C01EF3_Verification, swsResult, false );
					gVer.swsNote = _DEC_WS_DC4FC0C6_Native_PDB_digests_are_compared_with_the_SHA256_of_the_whole_file__Portable_PDB_digests_are_computed_with_the_PDB_ID_zeroed_;
					gVer.crNote = crResult == cColors.crWarning ? cColors.crWarning : cColors.crSubtle;
					vRight.push_back( gVer );
				}
				else if ( peEntry->iddDir.Type == D::MX_DT_EMBEDDED_PORTABLE_PDB ) {
					CPePropertyGrid::MX_GROUP gExt;
					fProp( gExt, _DEC_WS_7581B606_Extraction, peEntry->vDecompressed.size() ? _DEC_WS_8F45EA9C_Extract_Data_offers_the_compressed_payload_or_the_decompressed__pdb : _DEC_WS_06D42736_Only_the_compressed_payload_can_be_extracted, false );
					fProp( gExt, _DEC_WS_1DAE325E_Native_Symbols, _DEC_WS_73B00FE5_None__managed_metadata_only_, false );
					vRight.push_back( gExt );
				}
				const D::MX_TABLE & tTable = peEntry->tTable;
				if ( tTable.vColumns.size() ) {
					std::vector<CPeTable::MX_COLUMN> vColumns( tTable.vColumns.size() );
					for ( size_t I = 0; I < vColumns.size(); ++I ) {
						vColumns[I].swsTitle = CSecureWString( tTable.vColumns[I] );
						vColumns[I].iWidth = 110;
						bool bHex = tTable.vRows.size() != 0;
						for ( size_t R = 0; R < std::min<size_t>( tTable.vRows.size(), 4 ) && bHex; ++R ) {
							const std::wstring & wsCell = I < tTable.vRows[R].vCells.size() ? tTable.vRows[R].vCells[I] : std::wstring();
							bHex = wsCell.size() > 2 && wsCell[0] == L'0' && wsCell[1] == L'x';
						}
						vColumns[I].bMono = bHex;
					}
					vColumns.back().bStretch = true;
					if ( peEntry->iddDir.Type == D::MX_DT_POGO || peEntry->iddDir.Type == D::MX_DT_COFF ) {
						vColumns[peEntry->iddDir.Type == D::MX_DT_POGO ? 0 : 1].iWidth = 240;
						vColumns[peEntry->iddDir.Type == D::MX_DT_POGO ? 0 : 1].bTextSort = true;
					}
					if ( peEntry->iddDir.Type == D::MX_DT_EX_DLLCHARACTERISTICS ) { vColumns[1].iWidth = 360; }
					m_ptDecoded->SetColumns( vColumns );
					for ( size_t R = 0; R < tTable.vRows.size(); ++R ) {
						const D::MX_ROW & rSrc = tTable.vRows[R];
						CPeTable::MX_ROW rRow;
						rRow.ui32Id = uint32_t( R );
						for ( auto & aCell : rSrc.vCells ) { rRow.vCells.push_back( CSecureWString( aCell ) ); }
						if ( rSrc.bRange && rSrc.vCells.size() && peEntry->iddDir.Type == D::MX_DT_POGO && m_ui32AddressMode == MX_AM_PREFERRED_VA && rRow.vCells.size() > 1 ) { rRow.vCells[1] = AddressText( rSrc.ui32Rva ); }
						rRow.vSortKeys = rSrc.vKeys;
						rRow.vColors.assign( rRow.vCells.size(), CLR_INVALID );
						if ( rSrc.bProblem && rRow.vColors.size() ) { rRow.vColors.back() = cColors.crWarning; rRow.vColors[0] = cColors.crWarning; }
						vRows.push_back( std::move( rRow ) );
					}
				}
			}
			m_ptDecoded->SetRows( vRows );
			if ( m_sSelRow < vRows.size() ) { m_ptDecoded->SetSelectedId( uint32_t( m_sSelRow ), false ); }
			if ( dLayout.vBoxes.size() ) { m_pddDiagram->SetData( CPeDebugDiagram::MX_M_LAYOUT, dLayout ); }
		}
		m_ppgLeft->SetGroups( vLeft );
		m_ppgRight->SetGroups( vRight );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeDebugPage::UpdateButtons() {
		const D::MX_ENTRY * peEntry = m_sSelEntry < m_diDebug.Entries().size() ? &m_diDebug.Entries()[m_sSelEntry] : nullptr;
		auto fEnable = []( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		fEnable( m_pwButtons[0], peEntry && peEntry->bRecordFile );
		fEnable( m_pwButtons[1], peEntry && peEntry->bPayloadFile && peEntry->iddDir.SizeOfData );
		fEnable( m_pwButtons[2], peEntry && peEntry->vPayload.size() );
		CSymbolManager::MX_EXPECTED eExp;
		const bool bExpected = Expected( eExp );
		fEnable( m_pwLocate, bExpected );
		bool bRange = false, bCode = false;
		if ( peEntry && m_sSelRow < peEntry->tTable.vRows.size() && m_ppoPeObject ) {
			const D::MX_ROW & rRow = peEntry->tTable.vRows[m_sSelRow];
			uint64_t ui64Off = 0;
			bRange = rRow.bRange && !rRow.bProblem && m_ppoPeObject->RvaToFileOffset( rRow.ui32Rva, ui64Off );
			bCode = bRange && m_diDebug.SectionIsCode( m_diDebug.SectionForRva( rRow.ui32Rva ) );
		}
		fEnable( m_pwRangeButtons[0], bRange );
		fEnable( m_pwRangeButtons[1], bCode );
		const bool bSearching = m_pssSearch != nullptr;
		fEnable( m_pwSymbolButtons[0], bExpected && !bSearching );
		fEnable( m_pwSymbolButtons[1], m_sSelCandidate < m_vCandidates.size() && m_vCandidates[m_sSelCandidate].bLoadable && !bSearching );
		fEnable( m_pwSymbolButtons[2], m_pssSymbols != nullptr );
		fEnable( m_pwSymbolButtons[3], bExpected && !bSearching );
		bool bSymFile = false, bSymCode = false;
		if ( m_pssSymbols && m_sSelSymbol < m_pssSymbols->vSymbols.size() && m_ppoPeObject ) {
			const CPdbFile::MX_SYMBOL & sSym = m_pssSymbols->vSymbols[m_sSelSymbol];
			uint64_t ui64Off = 0;
			bSymFile = m_ppoPeObject->RvaToFileOffset( sSym.ui32Rva, ui64Off );
			bSymCode = bSymFile && sSym.bCode && m_diDebug.SectionIsCode( m_diDebug.SectionForRva( sSym.ui32Rva ) );
		}
		fEnable( m_pwBrowserButtons[0], bSymFile );
		fEnable( m_pwBrowserButtons[1], bSymCode );
	}

	/**
	 * Fills the symbol browser.
	 **/
	void CPeDebugPage::FillSymbols() {
		if ( !m_ptSymbols ) { return; }
		const MX_COLORS & cColors = Colors();
		m_vShownSymbols.clear();
		std::vector<CPeTable::MX_ROW> vRows;
		if ( m_pssSymbols && m_ppoPeObject ) {
			const auto & vSyms = m_pssSymbols->vSymbols;
			if ( m_vInferredSizes.size() != vSyms.size() ) {
				m_vInferredSizes.assign( vSyms.size(), 0 );
				CPeExceptions eExc;
				if ( eExc.Load( (*m_ppoPeObject) ) ) {
					for ( size_t I = 0; I < vSyms.size(); ++I ) {
						if ( vSyms[I].bSizeKnown || !vSyms[I].bCode ) { continue; }
						const size_t sEntry = eExc.FindByBegin( vSyms[I].ui32Rva );
						if ( sEntry < eExc.Entries().size() ) { m_vInferredSizes[I] = eExc.Entries()[sEntry].ui32End - eExc.Entries()[sEntry].ui32Begin; }
					}
				}
			}
			const size_t sMaxRows = 100000;
			for ( size_t I = 0; I < vSyms.size() && m_vShownSymbols.size() < sMaxRows; ++I ) {
				const CPdbFile::MX_SYMBOL & sSym = vSyms[I];
				if ( m_ui32Kind && sSym.ui32Kind + 1 != m_ui32Kind ) { continue; }
				if ( m_swsSymbolFilter.size() ) {
					std::wstring wsHay;
					AppendLower( wsHay, CPeDebugInfo::Utf8( sSym.sName ) );
					AppendLower( wsHay, CPeFormat::Hex( sSym.ui32Rva, 8 ) );
					AppendLower( wsHay, CPeFormat::Hex( m_diDebug.ImageBase() + sSym.ui32Rva, m_diDebug.Is64() ? 16 : 8 ) );
					AppendLower( wsHay, CPdbFile::KindName( sSym.ui32Kind ) );
					if ( wsHay.find( m_swsSymbolFilter ) == std::wstring::npos ) { continue; }
				}
				m_vShownSymbols.push_back( I );
			}
			const bool bDemangle = m_vShownSymbols.size() <= 20000;
			vRows.reserve( m_vShownSymbols.size() );
			for ( size_t sIdx : m_vShownSymbols ) {
				const CPdbFile::MX_SYMBOL & sSym = vSyms[sIdx];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( sIdx );
				CSecureWString swsSize = CPeFormat::Dash();
				COLORREF crSize = cColors.crSubtle;
				uint64_t ui64SizeKey = 0;
				if ( sSym.bSizeKnown ) {
					swsSize = CPeFormat::Hex( sSym.ui32Size, 1 );
					crSize = CLR_INVALID;
					ui64SizeKey = sSym.ui32Size;
				}
				else if ( m_vInferredSizes[sIdx] ) {
					swsSize = CSecureWString( 1, wchar_t( 0x2248 ) ) + CPeFormat::Hex( m_vInferredSizes[sIdx], 1 );
					ui64SizeKey = m_vInferredSizes[sIdx];
				}
				rRow.vCells = { AddressText( sSym.ui32Rva ), swsSize, CSecureWString( CPdbFile::KindName( sSym.ui32Kind ) ) + (sSym.bLocal ? _DEC_WS_0833531E___static_ : CSecureWString()),
					bDemangle ? DisplayName( sSym.sName ) : CSecureWString( CPeDebugInfo::Utf8( sSym.sName ) ) };
				rRow.vSortKeys = { sSym.ui32Rva, ui64SizeKey, 0, 0 };
				rRow.vColors = { CLR_INVALID, crSize, cColors.crSubtle, CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
		}
		m_ptSymbols->SetRows( vRows );
		if ( m_sSelSymbol != SIZE_MAX ) { m_ptSymbols->SetSelectedId( uint32_t( m_sSelSymbol ), false ); }
	}

	/**
	 * Fills the candidate list.
	 **/
	void CPeDebugPage::FillCandidates() {
		if ( !m_ptCandidates ) { return; }
		const MX_COLORS & cColors = Colors();
		CSymbolManager::MX_EXPECTED eExp;
		const bool bExpected = Expected( eExp );
		const D::MX_ENTRY * peEmb = EmbeddedPdb();
		if ( bExpected && peEmb && peEmb->bPdbId && m_ppoPeObject ) {
			bool bHave = false;
			for ( auto & aCand : m_vCandidates ) { bHave = bHave || aCand.ui32Source == M::MX_SRC_EMBEDDED; }
			if ( !bHave ) {
				M::MX_CANDIDATE cEmb;
				cEmb.wsPath = m_ppoPeObject->GetPath();
				cEmb.ui32Source = M::MX_SRC_EMBEDDED;
				cEmb.wsSourceText = _DEC_WS_1B068C34_Debug_entry_ + IndexText( peEmb->ui32Index );
				cEmb.iIdentity.bValid = true;
				cEmb.iIdentity.ui32Format = CPdbFile::MX_F_PORTABLE;
				std::copy( peEmb->ui8PdbId, peEmb->ui8PdbId + 16, cEmb.iIdentity.ui8Guid );
				cEmb.iIdentity.ui32Stamp = uint32_t( peEmb->ui8PdbId[16] ) | (uint32_t( peEmb->ui8PdbId[17] ) << 8) | (uint32_t( peEmb->ui8PdbId[18] ) << 16) | (uint32_t( peEmb->ui8PdbId[19] ) << 24);
				cEmb.iIdentity.ui32Age = 1;
				cEmb.bGuid = eExp.ui32Format == CPdbFile::MX_F_PORTABLE && std::equal( eExp.ui8Guid, eExp.ui8Guid + 16, cEmb.iIdentity.ui8Guid );
				cEmb.bAge = eExp.ui32Format == CPdbFile::MX_F_PORTABLE && eExp.ui32Stamp == cEmb.iIdentity.ui32Stamp;
				cEmb.ui32Match = (cEmb.bGuid && cEmb.bAge) ? M::MX_M_MATCH : (eExp.ui32Format == CPdbFile::MX_F_PORTABLE ? M::MX_M_MISMATCH : M::MX_M_WRONG_FORMAT);
				cEmb.bLoadable = cEmb.ui32Match == M::MX_M_MATCH;
				cEmb.wsDetails = cEmb.bLoadable ? _DEC_WS_F6C49B9E_The_embedded_Portable_PDB_matches_the_CodeView_record__GUID_and_stamp__ : _DEC_WS_85B67298_The_embedded_Portable_PDB_does_not_match_the_CodeView_record_;
				m_vCandidates.insert( m_vCandidates.begin(), cEmb );
			}
		}
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_vCandidates.size(); ++I ) {
			const M::MX_CANDIDATE & cCand = m_vCandidates[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			CSecureWString swsIdentity;
			COLORREF crIdentity = cColors.crSubtle;
			switch ( cCand.ui32Match ) {
				case M::MX_M_MATCH : { swsIdentity = CheckMark() + _DEC_WS_CBD6B989__Match; crIdentity = cColors.crGood; break; }
				case M::MX_M_CHECKSUM : { swsIdentity = CautionMark() + _DEC_WS_6E14C71D__Checksum_differs; crIdentity = cColors.crWarning; break; }
				case M::MX_M_MISMATCH : { swsIdentity = CrossMark() + _DEC_WS_F9810570__Mismatch; crIdentity = cColors.crBad; break; }
				case M::MX_M_WRONG_FORMAT : { swsIdentity = CrossMark() + _DEC_WS_9C01134F__Wrong_format; crIdentity = cColors.crBad; break; }
				default : { swsIdentity = _DEC_WS_8CAEB9C5_Unreadable; }
			}
			const bool bLoaded = m_pssSymbols && M::Key( m_pssSymbols->wsPdbPath ) == M::Key( cCand.wsPath ) && m_pssSymbols->ui32Source == cCand.ui32Source;
			if ( bLoaded ) { swsIdentity += _DEC_WS_E6F6755D___loaded_; }
			CSecureWString swsAge = cCand.iIdentity.bValid ? (cCand.iIdentity.ui32Format == CPdbFile::MX_F_PORTABLE ? CPeFormat::Hex( cCand.iIdentity.ui32Stamp, 8 ) : CPeFormat::Dec( cCand.iIdentity.ui32Age )) : CPeFormat::Dash();
			rRow.vCells = { CSecureWString( cCand.wsPath ), CSecureWString( M::SourceName( cCand.ui32Source ) ), swsAge, swsIdentity };
			rRow.vColors = { CLR_INVALID, cColors.crSubtle, cCand.bAge ? CLR_INVALID : cColors.crWarning, crIdentity };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptCandidates->SetRows( vRows );
		if ( m_sSelCandidate >= m_vCandidates.size() ) {
			m_sSelCandidate = SIZE_MAX;
			for ( size_t I = 0; I < m_vCandidates.size() && m_sSelCandidate == SIZE_MAX; ++I ) {
				if ( m_vCandidates[I].bLoadable ) { m_sSelCandidate = I; }
			}
			if ( m_sSelCandidate == SIZE_MAX && m_vCandidates.size() ) { m_sSelCandidate = 0; }
		}
		if ( m_sSelCandidate != SIZE_MAX ) { m_ptCandidates->SetSelectedId( uint32_t( m_sSelCandidate ), false ); }
		UpdateButtons();
	}

	/**
	 * Updates the symbol-file checks of the debug information.
	 **/
	void CPeDebugPage::UpdateSymbolChecks() {
		CSymbolManager::MX_EXPECTED eExp;
		if ( !Expected( eExp ) ) { return; }
		if ( m_pssSymbols ) {
			std::wstring wsFile = m_pssSymbols->wsPdbPath;
			m_diDebug.SetCheck( D::MX_C_SYMBOL_IDENTITY, D::MX_R_PASS, 0, _DEC_WS_8390C4F5_Loaded_ + wsFile + _DEC_WS_D17CB4F2___its_identity_matches_ );
		}
		else {
			size_t sMatch = 0, sMismatch = 0;
			std::wstring wsFirstBad;
			for ( auto & aCand : m_vCandidates ) {
				if ( aCand.ui32Match == M::MX_M_MATCH || aCand.ui32Match == M::MX_M_CHECKSUM ) { ++sMatch; }
				else if ( aCand.ui32Match == M::MX_M_MISMATCH || aCand.ui32Match == M::MX_M_WRONG_FORMAT ) {
					++sMismatch;
					if ( wsFirstBad.empty() ) { wsFirstBad = aCand.wsPath + _DEC_WS_5F1EEC4E___ + aCand.wsDetails; }
				}
			}
			if ( sMatch ) { m_diDebug.SetCheck( D::MX_C_SYMBOL_IDENTITY, D::MX_R_PASS, 0, CPeDebugInfo::Dec( sMatch ) + (sMatch == 1 ? _DEC_WS_7428CF14__matching_symbol_file_was_found_ : _DEC_WS_69CE55E8__matching_symbol_files_were_found_) ); }
			else if ( sMismatch ) { m_diDebug.SetCheck( D::MX_C_SYMBOL_IDENTITY, D::MX_R_FAIL, sMismatch, wsFirstBad ); }
			else { m_diDebug.SetCheck( D::MX_C_SYMBOL_IDENTITY, D::MX_R_INFO, 0, _DEC_WS_82B643D7_No_symbol_file_has_been_examined__use_Find_Symbols_on_the_Symbol_Files_tab_ ); }
		}
		const D::MX_ENTRY * peSum = m_diDebug.ChecksumEntry();
		if ( peSum && peSum->vProblems.empty() ) {
			const M::MX_CANDIDATE * pcChecked = nullptr;
			for ( auto & aCand : m_vCandidates ) {
				if ( aCand.bChecksumChecked && (!pcChecked || aCand.bChecksumMatch) ) { pcChecked = &aCand; }
			}
			if ( pcChecked && pcChecked->bChecksumMatch ) { m_diDebug.SetCheck( D::MX_C_SYMBOL_CHECKSUM, D::MX_R_PASS, 0, _DEC_WS_89C0F16C_The_checksum_matches_ + pcChecked->wsPath + _DEC_WS_0ED4E242__ ); }
			else if ( pcChecked ) {
				m_diDebug.SetCheck( D::MX_C_SYMBOL_CHECKSUM, pcChecked->iIdentity.ui32Format == CPdbFile::MX_F_PORTABLE ? D::MX_R_FAIL : D::MX_R_WARNING, 1,
					_DEC_WS_46604541_The_checksum_does_not_match_ + pcChecked->wsPath + (pcChecked->iIdentity.ui32Format == CPdbFile::MX_F_PORTABLE ? _DEC_WS_CB89E846___the_file_was_modified_ : _DEC_WS_64038706___compared_with_the_SHA256_of_the_whole_file__) );
			}
		}
	}

	/**
	 * Starts a symbol search.
	 *
	 * \param _ui32Sources The sources (CSymbolManager::MX_SEARCH_SOURCES).
	 * \param _bAutoLoad True to load the first match when the search ends.
	 **/
	void CPeDebugPage::FindSymbols( uint32_t _ui32Sources, bool _bAutoLoad ) {
		CSymbolManager::MX_EXPECTED eExp;
		if ( !Expected( eExp ) || m_pssSearch ) { return; }
		std::vector<M::MX_CANDIDATE> vKeep;
		for ( auto & aCand : m_vCandidates ) {
			if ( aCand.ui32Source == M::MX_SRC_EMBEDDED || aCand.ui32Source == M::MX_SRC_BROWSED ) { vKeep.push_back( aCand ); }
		}
		m_vCandidates = std::move( vKeep );
		m_vLog.clear();
		m_sSelCandidate = SIZE_MAX;
		m_pssSearch = M::Instance().BeginSearch( eExp, _ui32Sources );
		m_bAutoLoad = _bAutoLoad;
		if ( !m_pssSearch ) {
			m_swsSymbolMessage = _DEC_WS_E805D3FC_The_search_could_not_be_started_;
			m_bSymbolError = true;
		}
		else {
			m_swsSymbolMessage = _DEC_WS_1158BC55_Searching + Ellipsis();
			m_bSymbolError = false;
			::SetTimer( Wnd(), MX_SEARCH_TIMER, 150, NULL );
		}
		FillCandidates();
		Layout();
	}

	/**
	 * Collects the results of the running search.
	 *
	 * \param _bFinal True if the search has ended.
	 **/
	void CPeDebugPage::CollectSearch( bool _bFinal ) {
		if ( !m_pssSearch ) { return; }
		std::vector<M::MX_CANDIDATE> vFound;
		std::wstring wsStatus;
		{
			std::lock_guard<std::mutex> lgLock( m_pssSearch->mLock );
			vFound = m_pssSearch->vCandidates;
			m_vLog = m_pssSearch->vLog;
			wsStatus = m_pssSearch->wsStatus;
		}
		std::vector<M::MX_CANDIDATE> vAll;
		for ( auto & aCand : m_vCandidates ) {
			if ( aCand.ui32Source == M::MX_SRC_EMBEDDED || aCand.ui32Source == M::MX_SRC_BROWSED ) { vAll.push_back( aCand ); }
		}
		for ( auto & aCand : vFound ) { vAll.push_back( aCand ); }
		m_vCandidates = std::move( vAll );
		if ( _bFinal ) {
			::KillTimer( Wnd(), MX_SEARCH_TIMER );
			m_pssSearch.reset();
			size_t sMatches = 0;
			for ( auto & aCand : m_vCandidates ) { sMatches += aCand.bLoadable ? 1 : 0; }
			m_swsSymbolMessage = sMatches ? (CPeFormat::Dec( sMatches ) + (sMatches == 1 ? _DEC_WS_86573EC8__matching_symbol_file_found_ : _DEC_WS_EAD967B4__matching_symbol_files_found_)) :
				(m_vCandidates.size() ? _DEC_WS_CFD6A7F5_Candidates_were_found__but_none_matches_the_image_ : _DEC_WS_59C7420E_No_symbol_files_were_found_in_the_selected_sources_);
			m_bSymbolError = sMatches == 0;
		}
		else { m_swsSymbolMessage = wsStatus.size() ? CSecureWString( wsStatus ) : (_DEC_WS_1158BC55_Searching + Ellipsis()); }
		FillCandidates();
		UpdateSymbolChecks();
		if ( _bFinal && m_bAutoLoad ) {
			m_bAutoLoad = false;
			for ( size_t I = 0; I < m_vCandidates.size(); ++I ) {
				if ( m_vCandidates[I].bLoadable && m_vCandidates[I].ui32Source != M::MX_SRC_EMBEDDED ) {
					LoadCandidate( I );
					return;
				}
			}
		}
		if ( m_ptsTabs && (m_ptsTabs->Selected() == MX_IT_DECODED || m_ptsTabs->Selected() == MX_IT_VALIDATION) ) { UpdateInspector(); }
		Layout();
	}

	/**
	 * Loads a candidate.
	 *
	 * \param _sCandidate The candidate.
	 **/
	void CPeDebugPage::LoadCandidate( size_t _sCandidate ) {
		if ( _sCandidate >= m_vCandidates.size() || !m_ppoPeObject ) { return; }
		const M::MX_CANDIDATE cCand = m_vCandidates[_sCandidate];
		if ( !cCand.bLoadable ) {
			m_swsSymbolMessage = _DEC_WS_5F07DE22_Load_rejected__ + CSecureWString( cCand.wsDetails );
			m_bSymbolError = true;
			Layout();
			return;
		}
		if ( cCand.ui32Source == M::MX_SRC_EMBEDDED ) {
			M::Instance().LoadEmbedded( m_ppoPeObject->GetPath(), cCand.iIdentity );
			m_swsSymbolMessage = _DEC_WS_B647DF98_The_embedded_Portable_PDB_is_associated_with_the_image__it_has_no_native_symbols__;
			m_bSymbolError = false;
			Layout();
			return;
		}
		::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		std::wstring wsError;
		if ( M::Instance().Load( cCand, m_ppoPeObject->GetPath(), m_ppoPeObject->Sections(), wsError ) ) {
			auto pssSet = M::Instance().Find( m_ppoPeObject->GetPath() );
			m_swsSymbolMessage = _DEC_WS_8390C4F5_Loaded_ + CPeFormat::Dec( pssSet ? pssSet->vSymbols.size() : 0 ) + _DEC_WS_4D10C286__symbols_from_ + CSecureWString( cCand.wsPath ) + _DEC_WS_0ED4E242__ +
				(cCand.ui32Match == M::MX_M_CHECKSUM ? _DEC_WS_528583AF___Warning__the_checksum_does_not_match_ : CSecureWString());
			m_bSymbolError = cCand.ui32Match == M::MX_M_CHECKSUM;
		}
		else {
			m_swsSymbolMessage = _DEC_WS_AAD811FC_The_symbols_could_not_be_loaded__ + CSecureWString( wsError );
			m_bSymbolError = true;
		}
		::SetCursor( ::LoadCursorW( NULL, IDC_ARROW ) );
		Layout();
	}

	/**
	 * Lets the user choose a symbol file to examine.
	 **/
	void CPeDebugPage::AddFile() {
		CSymbolManager::MX_EXPECTED eExp;
		if ( !Expected( eExp ) ) { return; }
		std::wstring wsFilter;
		auto fAdd = [&]( const CSecureWString &_swsText ) {
			wsFilter += _swsText;
			wsFilter.push_back( L'\0' );
		};
		fAdd( _DEC_WS_07374003_Program_databases____pdb_ );
		fAdd( _DEC_WS_FB62DE32___pdb );
		fAdd( _DEC_WS_C2547134_All_files______ );
		fAdd( _DEC_WS_1A27DADE____ );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		std::copy( eExp.wsPdbName.begin(), eExp.wsPdbName.begin() + std::min<size_t>( eExp.wsPdbName.size(), 0x7FFF ), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
		if ( !::GetOpenFileNameW( &ofnFile ) ) { return; }
		const std::wstring wsPath = ofnFile.lpstrFile;
		::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		M::MX_CANDIDATE cCand = M::Examine( wsPath, M::MX_SRC_BROWSED, wsPath, eExp, M::Instance().Settings().ui32ChecksumMode );
		::SetCursor( ::LoadCursorW( NULL, IDC_ARROW ) );
		for ( size_t I = m_vCandidates.size(); I-- > 0; ) {
			if ( M::Key( m_vCandidates[I].wsPath ) == M::Key( wsPath ) && m_vCandidates[I].ui32Source == M::MX_SRC_BROWSED ) { m_vCandidates.erase( m_vCandidates.begin() + I ); }
		}
		m_vCandidates.push_back( cCand );
		m_sSelCandidate = m_vCandidates.size() - 1;
		m_swsSymbolMessage = CSecureWString( M::MatchName( cCand.ui32Match ) ) + _DEC_WS_5F1EEC4E___ + CSecureWString( cCand.wsDetails );
		m_bSymbolError = !cCand.bLoadable;
		FillCandidates();
		UpdateSymbolChecks();
		Layout();
	}

	/**
	 * Builds the expected identity from the CodeView record.
	 *
	 * \param _eExpected Receives the identity.
	 * \return Returns true if the image has a CodeView record.
	 **/
	bool CPeDebugPage::Expected( CSymbolManager::MX_EXPECTED &_eExpected ) const {
		const D::MX_ENTRY * peCv = m_diDebug.CodeViewEntry();
		if ( !peCv || !m_ppoPeObject ) { return false; }
		const D::MX_CODEVIEW & cvCv = peCv->cvCodeView;
		_eExpected = CSymbolManager::MX_EXPECTED();
		_eExpected.wsImagePath = m_ppoPeObject->GetPath();
		_eExpected.ui32Format = cvCv.ui32Format == D::MX_CV_NB10 ? CPdbFile::MX_F_MSF2 : (cvCv.ui32Format == D::MX_CV_PORTABLE ? CPdbFile::MX_F_PORTABLE : CPdbFile::MX_F_MSF7);
		std::copy( cvCv.ui8Guid, cvCv.ui8Guid + 16, _eExpected.ui8Guid );
		_eExpected.ui32Signature = cvCv.ui32PdbSignature;
		_eExpected.ui32Age = cvCv.ui32Age;
		_eExpected.ui32Stamp = peCv->iddDir.TimeDateStamp;
		_eExpected.wsPdbName = D::PdbFileName( cvCv.sPath );
		if ( _eExpected.wsPdbName.empty() ) {
			std::wstring wsImage = m_ppoPeObject->GetPath();
			const size_t sSlash = wsImage.find_last_of( std::wstring( { L'\\', L'/' } ) );
			if ( sSlash != std::wstring::npos ) { wsImage = wsImage.substr( sSlash + 1 ); }
			const size_t sDot = wsImage.find_last_of( L'.' );
			if ( sDot != std::wstring::npos ) { wsImage = wsImage.substr( 0, sDot ); }
			if ( wsImage.size() ) { _eExpected.wsPdbName = wsImage + _DEC_WS_9775C196__pdb; }
		}
		_eExpected.wsRecordedPath = D::Utf8( cvCv.sPath );
		_eExpected.wsKey = D::SymbolStoreKey( cvCv );
		const D::MX_ENTRY * peSum = m_diDebug.ChecksumEntry();
		if ( peSum ) {
			_eExpected.sChecksumAlgorithm = peSum->cChecksum.sAlgorithm;
			_eExpected.vChecksum = peSum->cChecksum.vDigest;
		}
		return true;
	}

	/**
	 * Gets the embedded Portable PDB record, if any.
	 *
	 * \return Returns the entry, or nullptr.
	 **/
	const CPeDebugInfo::MX_ENTRY * CPeDebugPage::EmbeddedPdb() const {
		for ( auto & aEntry : m_diDebug.Entries() ) {
			if ( aEntry.iddDir.Type == D::MX_DT_EMBEDDED_PORTABLE_PDB && aEntry.bPdbId ) { return &aEntry; }
		}
		return nullptr;
	}

	/**
	 * Shows the context menu of the list.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeDebugPage::ListMenu( INT _iX, INT _iY ) {
		if ( !m_ptList || !m_ppoPeObject ) { return false; }
		const std::vector<uint32_t> vIds = m_ptList->SelectedIds();
		const auto & vEntries = m_diDebug.Entries();
		const D::MX_ENTRY * peEntry = m_sSelEntry < vEntries.size() ? &vEntries[m_sSelEntry] : nullptr;
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		auto fAnyCv = [&]() {
			for ( uint32_t ui32Id : vIds ) {
				if ( ui32Id < vEntries.size() && vEntries[ui32Id].iddDir.Type == D::MX_DT_CODEVIEW && vEntries[ui32Id].cvCodeView.ui32Format != D::MX_CV_NONE && vEntries[ui32Id].cvCodeView.ui32Format != D::MX_CV_OTHER ) { return true; }
			}
			return false;
		};
		bool bSum = false, bData = false, bFile = false, bRaw = false;
		for ( uint32_t ui32Id : vIds ) {
			if ( ui32Id >= vEntries.size() ) { continue; }
			bSum = bSum || vEntries[ui32Id].cChecksum.bValid;
			bData = bData || vEntries[ui32Id].iddDir.AddressOfRawData;
			bFile = bFile || vEntries[ui32Id].bPayloadFile;
			bRaw = bRaw || vEntries[ui32Id].vPayload.size();
		}
		CSymbolManager::MX_EXPECTED eExp;
		const bool bExpected = Expected( eExp );
		fItem( 1, _DEC_WS_FF6A888F_Copy_Debug__Type, vIds.size() != 0 );
		fItem( 2, _DEC_WS_DC4A7EDF_Copy__Record_RVA, vIds.size() != 0 );
		fItem( 3, _DEC_WS_4CB4F5A5_Copy__Data_RVA, bData );
		fItem( 4, _DEC_WS_6705F194_Copy__File_Offset, bFile );
		fItem( 5, _DEC_WS_E486875A_Copy_PDB__Path, fAnyCv() );
		fItem( 6, _DEC_WS_521A816D_Copy_PDB__GUID, fAnyCv() );
		fItem( 7, _DEC_WS_1D8724C3_Copy_Symbol_Store__Key, fAnyCv() );
		fItem( 8, _DEC_WS_9848D358_Copy__Checksum, bSum );
		fItem( 9, _DEC_WS_026EB90D_Copy_Ra_w_Bytes, bRaw || vIds.size() );
		fItem( 10, _DEC_WS_789954D1_Copy_R_ow, vIds.size() != 0 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 11, _DEC_WS_0D2831F4_Select__All, m_vShown.size() != 0 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 12, _DEC_WS_F6949386_Go_to_PE_S_tructure, true );
		fItem( 13, _DEC_WS_CEEF8CC8_Go_to_Se_ction, peEntry && peEntry->sSection != SIZE_MAX );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 14, _DEC_WS_B39A38B2_Find__Matching_Symbols, bExpected && !m_pssSearch );
		fItem( 15, _DEC_WS_8B2CFC49_E_xtract_Debug_Data + Ellipsis(), peEntry && peEntry->vPayload.size() );
		fItem( 16, _DEC_WS_8F7569E2__Export_Selected_Records + Ellipsis(), vIds.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rList = {};
			::GetWindowRect( m_ptList->Wnd(), &rList );
			_iX = rList.left + Scale( 24 );
			_iY = rList.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fJoin = [&]( const std::function<CSecureWString ( const D::MX_ENTRY & )> &_fFunc ) {
			CSecureWString swsRet;
			for ( uint32_t ui32Id : vIds ) {
				if ( ui32Id >= vEntries.size() ) { continue; }
				const CSecureWString swsOne = _fFunc( vEntries[ui32Id] );
				if ( swsOne.empty() ) { continue; }
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += swsOne;
			}
			return swsRet;
		};
		auto fIsCv = []( const D::MX_ENTRY &_eE ) { return _eE.iddDir.Type == D::MX_DT_CODEVIEW && _eE.cvCodeView.ui32Format != D::MX_CV_NONE && _eE.cvCodeView.ui32Format != D::MX_CV_OTHER; };
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), fJoin( []( const D::MX_ENTRY &_eE ) { return CSecureWString( D::TypeName( _eE.iddDir.Type ) ); } ) ); break; }
			case 2 : { CopyText( Wnd(), fJoin( []( const D::MX_ENTRY &_eE ) { return CPeFormat::Hex( _eE.ui32RecordRva, 8 ); } ) ); break; }
			case 3 : { CopyText( Wnd(), fJoin( []( const D::MX_ENTRY &_eE ) { return _eE.iddDir.AddressOfRawData ? CPeFormat::Hex( _eE.iddDir.AddressOfRawData, 8 ) : CSecureWString(); } ) ); break; }
			case 4 : { CopyText( Wnd(), fJoin( []( const D::MX_ENTRY &_eE ) { return _eE.bPayloadFile ? CPeFormat::Hex( _eE.ui64PayloadOffset, 8 ) : CSecureWString(); } ) ); break; }
			case 5 : { CopyText( Wnd(), fJoin( [&]( const D::MX_ENTRY &_eE ) { return fIsCv( _eE ) ? CSecureWString( D::Utf8( _eE.cvCodeView.sPath ) ) : CSecureWString(); } ) ); break; }
			case 6 : {
				CopyText( Wnd(), fJoin( [&]( const D::MX_ENTRY &_eE ) {
					if ( !fIsCv( _eE ) ) { return CSecureWString(); }
					return _eE.cvCodeView.ui32Format == D::MX_CV_NB10 ? CPeFormat::Hex( _eE.cvCodeView.ui32PdbSignature, 8 ) : CSecureWString( D::GuidText( _eE.cvCodeView.ui8Guid ) );
				} ) );
				break;
			}
			case 7 : { CopyText( Wnd(), fJoin( [&]( const D::MX_ENTRY &_eE ) { return fIsCv( _eE ) ? CSecureWString( D::SymbolStoreKey( _eE.cvCodeView ) ) : CSecureWString(); } ) ); break; }
			case 8 : {
				CopyText( Wnd(), fJoin( []( const D::MX_ENTRY &_eE ) {
					return _eE.cChecksum.bValid ? CSecureWString( D::Utf8( _eE.cChecksum.sAlgorithm ) + std::wstring( 1, L':' ) + D::HexString( _eE.cChecksum.vDigest.data(), _eE.cChecksum.vDigest.size() ) ) : CSecureWString();
				} ) );
				break;
			}
			case 9 : {
				CopyText( Wnd(), fJoin( []( const D::MX_ENTRY &_eE ) {
					const std::vector<uint8_t> & vBytes = _eE.vPayload;
					if ( vBytes.empty() ) { return CPeFormat::HexBytes( _eE.ui8Header, D::MX_ENTRY_SIZE ); }
					return CPeFormat::HexBytes( vBytes.data(), std::min<size_t>( vBytes.size(), 1024 * 1024 ) );
				} ) );
				break;
			}
			case 10 : { CopyText( Wnd(), m_ptList->SelectedText() ); break; }
			case 11 : { m_ptList->SelectAll(); break; }
			case 12 : {
				if ( m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, uint64_t( m_ppoPeObject->DataDirsOffset() ) + uint64_t( MX_IMAGE_DIRECTORY_ENTRY_DEBUG ) * 8, 0 ); }
				break;
			}
			case 13 : { if ( m_fOnAction && peEntry ) { m_fOnAction( MX_A_GO_TO_SECTION, peEntry->sSection, 0 ); } break; }
			case 14 : {
				if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_IT_FILES, false ); }
				FindSymbols( m_ui32Sources, false );
				UpdateInspector();
				Layout();
				break;
			}
			case 15 : { ExtractData( m_sSelEntry ); break; }
			case 16 : {
				std::vector<size_t> vExport;
				for ( uint32_t ui32Id : vIds ) {
					if ( ui32Id < vEntries.size() ) { vExport.push_back( ui32Id ); }
				}
				std::sort( vExport.begin(), vExport.end() );
				ExportEntries( vExport );
				break;
			}
			default : {}
		}
		return true;
	}

	/**
	 * Saves the payload of a record.
	 *
	 * \param _sEntry The record.
	 **/
	void CPeDebugPage::ExtractData( size_t _sEntry ) {
		if ( _sEntry >= m_diDebug.Entries().size() || !m_ppoPeObject ) { return; }
		const D::MX_ENTRY & eEntry = m_diDebug.Entries()[_sEntry];
		if ( eEntry.vPayload.empty() ) { return; }
		bool bDecompressed = false;
		if ( eEntry.vDecompressed.size() ) {
			HMENU hMenu = ::CreatePopupMenu();
			if ( !hMenu ) { return; }
			::AppendMenuW( hMenu, MF_STRING, 1, (_DEC_WS_3F0F14FB_Save_the__Compressed_Payload___mpdb_ + Ellipsis()).c_str() );
			::AppendMenuW( hMenu, MF_STRING, 2, (_DEC_WS_994CD437_Save_the__Decompressed_Portable_PDB___pdb_ + Ellipsis()).c_str() );
			POINT ptCursor = {};
			::GetCursorPos( &ptCursor );
			const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, ptCursor.x, ptCursor.y, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			if ( !iCmd ) { return; }
			bDecompressed = iCmd == 2;
		}
		std::wstring wsBase = m_ppoPeObject->GetPath();
		const size_t sSlash = wsBase.find_last_of( std::wstring( { L'\\', L'/' } ) );
		if ( sSlash != std::wstring::npos ) { wsBase = wsBase.substr( sSlash + 1 ); }
		const size_t sDot = wsBase.find_last_of( L'.' );
		if ( sDot != std::wstring::npos ) { wsBase = wsBase.substr( 0, sDot ); }
		std::wstring wsName = wsBase + _DEC_WS_E69DAB3B__debug + std::wstring( IndexText( _sEntry ).c_str() ) + _DEC_WS_29D6A3E8__ + D::TypeName( eEntry.iddDir.Type );
		std::wstring wsExt = D::ExtensionFor( eEntry );
		if ( bDecompressed ) {
			const D::MX_ENTRY * peCv = m_diDebug.CodeViewEntry();
			const std::wstring wsPdb = peCv ? D::PdbFileName( peCv->cvCodeView.sPath ) : std::wstring();
			wsName = wsPdb.size() ? wsPdb.substr( 0, wsPdb.find_last_of( L'.' ) ) : wsBase;
			wsExt = _DEC_WS_9775C196__pdb;
		}
		const std::vector<uint8_t> & vData = bDecompressed ? eEntry.vDecompressed : eEntry.vPayload;
		if ( SaveBytes( wsName, wsExt, vData.data(), vData.size() ) && !eEntry.bPayloadComplete && !bDecompressed ) {
			m_swsMessage += _DEC_WS_D0797C4F___Only_ + CPeFormat::Dec( eEntry.vPayload.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( eEntry.iddDir.SizeOfData ) + _DEC_WS_DCAC4314__bytes_were_readable_;
			m_bMessageError = true;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
	}

	/**
	 * Writes bytes to a file chosen by the user.
	 *
	 * \param _wsDefault The suggested file name.
	 * \param _wsExtension The extension with its dot.
	 * \param _pui8Data The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if the file was written.
	 **/
	bool CPeDebugPage::SaveBytes( const std::wstring &_wsDefault, const std::wstring &_wsExtension, const uint8_t * _pui8Data, size_t _sSize ) {
		std::wstring wsFilter;
		auto fAdd = [&]( const std::wstring &_wsText ) {
			wsFilter += _wsText;
			wsFilter.push_back( L'\0' );
		};
		const std::wstring wsPattern = std::wstring( 1, L'*' ) + _wsExtension;
		fAdd( _DEC_WS_29C8BB46_Debug_data__ + wsPattern + _DEC_WS_90B077E1__ );
		fAdd( wsPattern );
		fAdd( _DEC_WS_C2547134_All_files______ );
		fAdd( _DEC_WS_1A27DADE____ );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		const std::wstring wsDefault = _wsDefault + _wsExtension;
		std::copy( wsDefault.begin(), wsDefault.begin() + std::min<size_t>( wsDefault.size(), 0x7FFF ), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return false; }
		const std::wstring wsPath = ofnFile.lpstrFile;
		bool bOk = false;
		HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE ) {
			DWORD dwWritten = 0;
			bOk = _sSize == 0 || (::WriteFile( hFile, _pui8Data, DWORD( _sSize ), &dwWritten, NULL ) && dwWritten == _sSize);
			::CloseHandle( hFile );
			if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
		}
		m_bMessageError = !bOk;
		m_swsMessage = bOk ? (_DEC_WS_A53DFDE7_Saved_ + CPeFormat::Dec( _sSize ) + _DEC_WS_B9F080E3__bytes_to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) : (_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		::InvalidateRect( Wnd(), NULL, FALSE );
		return bOk;
	}

	/**
	 * Exports records to a file.
	 *
	 * \param _vEntries The records.
	 **/
	void CPeDebugPage::ExportEntries( const std::vector<size_t> &_vEntries ) {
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
		const std::wstring wsDefault = _DEC_WS_C0D5A998_DebugDirectory;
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

		constexpr size_t sCols = 14;
		const CSecureWString swsTitles[sCols] = { _DEC_WS_41B24805_Index, _DEC_WS_2CECF817_Type, _DEC_WS_67934C03_Type_Value, _DEC_WS_57F28B54_Size, _DEC_WS_26432A27_AddressOfRawData, _DEC_WS_26594F0E_PointerToRawData, _DEC_WS_52BE8619_TimeDateStamp, _DEC_WS_9BC722A8_Storage,
			_DEC_WS_EB78CFF1_Description, _DEC_WS_7CAC602A_Status, _DEC_WS_8933028B_PDB_Path, _DEC_WS_1DFA2206_GUID, _DEC_WS_997D5652_Age, _DEC_WS_768A04C6_Symbol_Store_Key };
		const CSecureWString swsKeys[sCols] = { _DEC_WS_80736701_index, _DEC_WS_8CDE5729_type, _DEC_WS_569CC223_typeValue, _DEC_WS_F7C0246A_size, _DEC_WS_317C515A_addressOfRawData, _DEC_WS_31663473_pointerToRawData, _DEC_WS_E1C0CDEC_timeDateStamp, _DEC_WS_547A1B34_storage,
			_DEC_WS_6DE44026_description, _DEC_WS_7B00651C_status, _DEC_WS_8BB19D19_pdbPath, _DEC_WS_2B6FCFB2_guid, _DEC_WS_A13010B2_age, _DEC_WS_A670CB30_symbolStoreKey };
		const auto & vEntries = m_diDebug.Entries();
		auto fCells = [&]( size_t _sIdx ) {
			const D::MX_ENTRY & eEntry = vEntries[_sIdx];
			const bool bCv = eEntry.iddDir.Type == D::MX_DT_CODEVIEW && eEntry.cvCodeView.ui32Format != D::MX_CV_NONE && eEntry.cvCodeView.ui32Format != D::MX_CV_OTHER;
			std::vector<CSecureWString> vCells = {
				CPeFormat::Dec( _sIdx ), CSecureWString( D::TypeName( eEntry.iddDir.Type ) ), CPeFormat::Dec( eEntry.iddDir.Type ), CPeFormat::Dec( eEntry.iddDir.SizeOfData ),
				CPeFormat::Hex( eEntry.iddDir.AddressOfRawData, 8 ), CPeFormat::Hex( eEntry.iddDir.PointerToRawData, 8 ), CPeFormat::Hex( eEntry.iddDir.TimeDateStamp, 8 ),
				CSecureWString( D::StorageName( eEntry.ui32Storage ) ), CSecureWString( eEntry.wsDescription ), CSecureWString( D::StatusName( eEntry.ui32Status ) ),
				bCv ? CSecureWString( D::Utf8( eEntry.cvCodeView.sPath ) ) : CSecureWString(),
				bCv ? (eEntry.cvCodeView.ui32Format == D::MX_CV_NB10 ? CPeFormat::Hex( eEntry.cvCodeView.ui32PdbSignature, 8 ) : CSecureWString( D::GuidText( eEntry.cvCodeView.ui8Guid ) )) : CSecureWString(),
				bCv ? CPeFormat::Dec( eEntry.cvCodeView.ui32Age ) : CSecureWString(), bCv ? CSecureWString( D::SymbolStoreKey( eEntry.cvCodeView ) ) : CSecureWString() };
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
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut += _DEC_WS_43865999___; }
					fJson( swsKeys[J] );
					wsOut += _DEC_WS_5F1EEC4E___;
					if ( J == 0 || J == 2 || J == 3 ) { wsOut += vCells[J]; }
					else if ( J == 12 && vCells[J].empty() ) { wsOut += _DEC_WS_25CBFC4F_null; }
					else if ( J == 12 ) { wsOut += vCells[J]; }
					else { fJson( vCells[J] ); }
				}
				wsOut.push_back( L'}' );
				if ( I + 1 < _vEntries.size() ) { wsOut.push_back( L',' ); }
				fNewLine();
			}
			wsOut.push_back( L']' );
			fNewLine();
		}
		else if ( ui32Format == MX_EF_TEXT ) {
			for ( size_t sIdx : _vEntries ) {
				const std::vector<CSecureWString> vCells = fCells( sIdx );
				wsOut += _DEC_WS_BEEE9AD2_Entry_ + IndexText( sIdx ) + _DEC_WS_EF331695___ + vCells[1];
				fNewLine();
				for ( size_t J = 2; J < sCols; ++J ) {
					if ( vCells[J].empty() ) { continue; }
					wsOut += _DEC_WS_17D132A8_____ + swsTitles[J] + _DEC_WS_5F1EEC4E___ + vCells[J];
					fNewLine();
				}
			}
		}
		else {
			const wchar_t wcSep = ui32Format == MX_EF_CSV ? L',' : L'\t';
			for ( size_t J = 0; J < sCols; ++J ) {
				if ( J ) { wsOut.push_back( wcSep ); }
				if ( ui32Format == MX_EF_CSV ) { fCsv( swsTitles[J] ); }
				else { wsOut += swsTitles[J]; }
			}
			fNewLine();
			for ( size_t sIdx : _vEntries ) {
				const std::vector<CSecureWString> vCells = fCells( sIdx );
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut.push_back( wcSep ); }
					if ( ui32Format == MX_EF_CSV ) { fCsv( vCells[J] ); }
					else {
						CSecureWString swsCell = vCells[J];
						for ( auto & aChar : swsCell ) {
							if ( aChar == L'\t' || aChar == L'\r' || aChar == L'\n' ) { aChar = L' '; }
						}
						wsOut += swsCell;
					}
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
		m_bMessageError = !bOk;
		m_swsMessage = bOk ? (_DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( _vEntries.size() ) + (_vEntries.size() == 1 ? _DEC_WS_2A507174__record_to_ : _DEC_WS_E26018A4__records_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) :
			(_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Determines whether a record passes the filters.
	 *
	 * \param _sEntry The record.
	 * \return Returns true if the record matches.
	 **/
	bool CPeDebugPage::Matches( size_t _sEntry ) const {
		const D::MX_ENTRY & eEntry = m_diDebug.Entries()[_sEntry];
		if ( m_ui32TypeFilter != 0xFFFFFFFF && eEntry.iddDir.Type != m_ui32TypeFilter ) { return false; }
		switch ( m_ui32Location ) {
			case MX_LF_MAPPED : { if ( eEntry.ui32Storage != D::MX_ST_MAPPED ) { return false; } break; }
			case MX_LF_FILE_ONLY : { if ( eEntry.ui32Storage != D::MX_ST_FILE_ONLY ) { return false; } break; }
			case MX_LF_NONE : { if ( eEntry.ui32Storage != D::MX_ST_NONE ) { return false; } break; }
			default : {}
		}
		if ( m_swsFilter.empty() ) { return true; }
		std::wstring wsHay;
		wsHay.reserve( 256 );
		AppendLower( wsHay, D::TypeName( eEntry.iddDir.Type ) );
		AppendLower( wsHay, D::Dec( eEntry.iddDir.Type ) );
		AppendLower( wsHay, D::Hex( eEntry.iddDir.AddressOfRawData, 8 ) );
		AppendLower( wsHay, D::Hex( m_diDebug.ImageBase() + eEntry.iddDir.AddressOfRawData, m_diDebug.Is64() ? 16 : 8 ) );
		AppendLower( wsHay, D::Hex( eEntry.iddDir.PointerToRawData, 8 ) );
		AppendLower( wsHay, D::Hex( eEntry.ui32RecordRva, 8 ) );
		AppendLower( wsHay, eEntry.wsDescription );
		AppendLower( wsHay, D::StatusName( eEntry.ui32Status ) );
		for ( auto & aProp : eEntry.vDecoded ) { AppendLower( wsHay, aProp.wsValue ); }
		return wsHay.find( m_swsFilter ) != std::wstring::npos;
	}

	/**
	 * Gets the cells of a record.
	 *
	 * \param _sEntry The record.
	 * \return Returns the cells in column order.
	 **/
	std::vector<CSecureWString> CPeDebugPage::EntryCells( size_t _sEntry ) const {
		const D::MX_ENTRY & eEntry = m_diDebug.Entries()[_sEntry];
		const MX_IMAGE_DEBUG_DIRECTORY & iddDir = eEntry.iddDir;
		return { IndexText( _sEntry ), CSecureWString( D::TypeName( iddDir.Type ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( iddDir.Type ) + _DEC_WS_90B077E1__, CPeFormat::Dec( iddDir.SizeOfData ) + _DEC_WS_4C8F16E1__B,
			iddDir.AddressOfRawData ? AddressText( iddDir.AddressOfRawData ) : CPeFormat::Dash(), iddDir.PointerToRawData ? CPeFormat::Hex( iddDir.PointerToRawData, 8 ) : CPeFormat::Dash(),
			eEntry.wsDescription.size() ? CSecureWString( eEntry.wsDescription ) : CPeFormat::Dash(), StatusLabel( eEntry.ui32Status ) };
	}

	/**
	 * Formats an RVA for the current address mode.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the address.
	 **/
	CSecureWString CPeDebugPage::AddressText( uint32_t _ui32Rva ) const {
		if ( m_ui32AddressMode == MX_AM_PREFERRED_VA ) { return CPeFormat::Hex( m_diDebug.ImageBase() + _ui32Rva, m_diDebug.Is64() ? 16 : 8 ); }
		return CPeFormat::Hex( _ui32Rva, 8 );
	}

	/**
	 * Gets the index text of a record.
	 *
	 * \param _sEntry The record.
	 * \return Returns the index (1-based, at least two digits).
	 **/
	CSecureWString CPeDebugPage::IndexText( size_t _sEntry ) const {
		CSecureWString swsRet = CPeFormat::Dec( _sEntry + 1 );
		const size_t sDigits = std::max<size_t>( CPeFormat::Dec( m_diDebug.Entries().size() ).size(), 2 );
		while ( swsRet.size() < sDigits ) { swsRet.insert( swsRet.begin(), L'0' ); }
		return swsRet;
	}

	/**
	 * Gets the display name of a symbol.
	 *
	 * \param _sName The raw name.
	 * \return Returns the demangled name, or the raw name.
	 **/
	CSecureWString CPeDebugPage::DisplayName( const std::string &_sName ) {
		if ( _sName.empty() ) { return CSecureWString(); }
		std::string sDemangled;
		if ( CDemangler::IsMangled( _sName ) && CDemangler::Demangle( _sName, sDemangled ) && sDemangled.size() ) { return CPeFormat::Wide( sDemangled ); }
		return CPeFormat::Wide( _sName );
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _ui32Status The status (CPeDebugInfo::MX_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeDebugPage::StatusColor( uint32_t _ui32Status ) const {
		switch ( _ui32Status ) {
			case D::MX_S_OK : { return Colors().crGood; }
			case D::MX_S_WARNING : { return Colors().crWarning; }
			case D::MX_S_INVALID : { return Colors().crBad; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the text of a status with its symbol.
	 *
	 * \param _ui32Status The status (CPeDebugInfo::MX_STATUS).
	 * \return Returns the text.
	 **/
	CSecureWString CPeDebugPage::StatusLabel( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case D::MX_S_OK : { return CheckMark() + _DEC_WS_51E35420__OK; }
			case D::MX_S_WARNING : { return CautionMark() + _DEC_WS_8ECBC71B__Warning; }
			case D::MX_S_INVALID : { return CrossMark() + _DEC_WS_351C215D__Invalid; }
			default : { return CSecureWString( D::StatusName( _ui32Status ) ); }
		}
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeDebugPage::ControlText( const CWidget * _pwControl ) {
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
	int CPeDebugPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Measures and optionally draws the summary lines under the title.
	 *
	 * \param _hDc The device context.
	 * \param _bDraw True to draw.
	 * \return Returns the bottom of the summary in content coordinates.
	 **/
	int CPeDebugPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		if ( m_vSummary.empty() ) { return iY; }
		int iX = iMargin;
		for ( auto & aPart : m_vSummary ) {
			const int iLabW = TextWidth( _hDc, aPart.first.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, aPart.second.c_str(), MX_F_MONO );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.first.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				Text( _hDc, aPart.second.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iSmallH ), MX_F_MONO, cColors.crText, uiLine );
			}
			iX += iLabW + Scale( 5 ) + iValW + Scale( 20 );
		}
		iY += iSmallH + Scale( 10 );
		if ( _bDraw ) {
			LSW_RECT rLine( iMargin, iY - m_iScrollY, iMargin + iWidth, iY - m_iScrollY + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		}
		iY += Scale( 10 );
		struct MX_PART {
			CSecureWString												swsLabel;
			CSecureWString												swsValue;
			COLORREF													crValue;
		};
		std::vector<MX_PART> vParts;
		const D::MX_ENTRY * peCv = m_diDebug.CodeViewEntry();
		if ( peCv ) {
			const uint32_t ui32F = peCv->cvCodeView.ui32Format;
			vParts.push_back( { _DEC_WS_360ED2CE_CodeView_, ui32F == D::MX_CV_NB10 ? _DEC_WS_C9159EA2_NB10 : (ui32F == D::MX_CV_PORTABLE ? _DEC_WS_0D82BFAB_RSDS__Portable_PDB_ : _DEC_WS_48CD0293_RSDS), cColors.crGood } );
			const std::wstring wsPdb = D::PdbFileName( peCv->cvCodeView.sPath );
			vParts.push_back( { _DEC_WS_99990197_PDB_, wsPdb.size() ? CSecureWString( wsPdb ) : CPeFormat::Dash(), cColors.crText } );
		}
		else { vParts.push_back( { _DEC_WS_360ED2CE_CodeView_, _DEC_WS_DFA2AFF1_None, cColors.crSubtle } ); }
		vParts.push_back( { _DEC_WS_137FBB10_Reproducible_build_, m_diDebug.Reproducible() ? _DEC_WS_4563817F_Declared : _DEC_WS_C5CF5B7E_Not_declared, m_diDebug.Reproducible() ? cColors.crGood : cColors.crSubtle } );
		CSecureWString swsSymbols = _DEC_WS_FDC15162_Not_loaded;
		COLORREF crSymbols = cColors.crSubtle;
		if ( m_pssSymbols ) {
			if ( m_pssSymbols->ui32Source == M::MX_SRC_EMBEDDED ) { swsSymbols = _DEC_WS_49D0D3B3_Embedded_Portable_PDB; }
			else { swsSymbols = _DEC_WS_2AE3D120_Loaded__ + CPeFormat::Dec( m_pssSymbols->vSymbols.size() ) + _DEC_WS_90B077E1__; }
			crSymbols = m_pssSymbols->bChecksumWarning ? cColors.crWarning : cColors.crGood;
		}
		else if ( EmbeddedPdb() ) { swsSymbols = _DEC_WS_3856F1E3_Not_loaded__embedded_PDB_available_; }
		vParts.push_back( { _DEC_WS_7075A08B_Symbols_, swsSymbols, crSymbols } );
		iX = iMargin;
		for ( auto & aPart : vParts ) {
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, aPart.swsValue.c_str(), MX_F_SMALL );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crText, uiLine );
				Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, iX + iLabW + Scale( 5 ) + iValW, iDy + iSmallH ), MX_F_SMALL, aPart.crValue, uiLine );
			}
			iX += iLabW + Scale( 5 ) + iValW + Scale( 20 );
		}
		return iY + iSmallH;
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeDebugPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	void CPeDebugPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_8F1EEB0B_Debug_Information;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		if ( m_ppoPeObject ) {
			CSecureWString swsArch;
			switch ( m_ppoPeObject->CoffHeader().Machine ) {
				case 0x8664 : { swsArch = _DEC_WS_15F446D8_AMD64; break; }
				case 0x014C : { swsArch = _DEC_WS_BC40137E_IA_32; break; }
				case 0xAA64 : { swsArch = _DEC_WS_125F3A9E_ARM64; break; }
				case 0xA641 : { swsArch = _DEC_WS_0ACCD5EC_ARM64EC; break; }
				case 0xA64E : { swsArch = _DEC_WS_A017D732_ARM64X; break; }
				case 0x01C4 : { swsArch = _DEC_WS_7945F261_ARMv7__Thumb_2_; break; }
				case 0x0200 : { swsArch = _DEC_WS_2854420E_IA_64; break; }
				default : { swsArch = CPeFormat::Hex( m_ppoPeObject->CoffHeader().Machine, 4 ); }
			}
			const CSecureWString swsChip = (m_diDebug.Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32) + CPeFormat::Dot() + swsArch;
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		SummaryBottom( _hDc, true );
		auto fCard = [&]( const LSW_RECT &_rCard, COLORREF _crFill ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), _crFill, cColors.crBorder, true );
		};
		auto fTop = [&]( const CWidget * _pwControl ) {
			RECT rCtl = {};
			if ( _pwControl && _pwControl->Wnd() ) { ::GetWindowRect( _pwControl->Wnd(), &rCtl ); }
			POINT ptTop = { rCtl.left, rCtl.top };
			::ScreenToClient( Wnd(), &ptTop );
			return ptTop;
		};
		if ( m_rMessageCard.right > m_rMessageCard.left ) {
			fCard( m_rMessageCard, cColors.crBack );
			const CSecureWString swsHead = _DEC_WS_E25A3A28_No_debug_directory;
			const CSecureWString swsBody = _DEC_WS_CA858A3E_This_image_has_no_IMAGE_DIRECTORY_ENTRY_DEBUG__so_it_records_no_PDB__no_reproducible_build_marker__and_no_extended_DLL_characteristics___Release_builds_are_often_stripped_this_way__symbols_cannot_be_matched_without_a_CodeView_record_;
			LSW_RECT rHead( m_rMessageCard.left + iPad, fY( m_rMessageCard.top + iPad ), m_rMessageCard.right - iPad, fY( m_rMessageCard.top + iPad ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, swsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			LSW_RECT rBody( rHead.left, rHead.bottom + Scale( 6 ), rHead.right, fY( m_rMessageCard.bottom - iPad ) );
			Text( _hDc, swsBody.c_str(), rBody, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		if ( !m_diDebug.Present() ) { return; }
		fCard( m_rToolbarCard, cColors.crBack );
		fCard( m_rListCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );
		{
			const CSecureWString swsLabels[3] = { _DEC_WS_97F15F00_Type_, _DEC_WS_9A17312D_Location_, _DEC_WS_77CAA9B0_Address_ };
			for ( size_t I = 0; I < 3; ++I ) {
				LSW_RECT rLabel( m_ptLabels[I].x, fY( m_ptLabels[I].y ), m_ptLabels[I].x + Scale( 140 ), fY( m_ptLabels[I].y ) + m_iCtrlH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}
		{
			const int iFootTop = fY( m_iListFootY );
			LSW_RECT rLine( m_rListCard.left + 1, iFootTop, m_rListCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rListCard.left + iPad, iFootTop, m_rListCard.right - iPad, fY( m_rListCard.bottom ) );
			uint64_t ui64Payload = 0;
			for ( size_t sIdx : m_vShown ) { ui64Payload += m_diDebug.Entries()[sIdx].iddDir.SizeOfData; }
			const CSecureWString swsLeft = CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_diDebug.Entries().size() ) + _DEC_WS_9DA53A07__records + CPeFormat::Dot() + CPeFormat::Dec( ui64Payload ) + _DEC_WS_CB1DE237__payload_bytes;
			const CSecureWString swsRight = m_swsMessage.size() ? m_swsMessage : _DEC_WS_0D3D8537_IMAGE_DEBUG_DIRECTORY + CPeFormat::Dot() + _DEC_WS_2F91B6F1_28_bytes_entry;
			const int iLeftW = TextWidth( _hDc, swsLeft.c_str(), MX_F_SMALL );
			Text( _hDc, swsLeft.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, uiLine );
			LSW_RECT rRight = rFoot;
			rRight.left = std::min<LONG>( rFoot.right, rFoot.left + iLeftW + Scale( 16 ) );
			Text( _hDc, swsRight.c_str(), rRight, MX_F_SMALL, m_swsMessage.empty() ? cColors.crSubtle : (m_bMessageError ? cColors.crWarning : cColors.crGood), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		const D::MX_ENTRY * peEntry = m_sSelEntry < m_diDebug.Entries().size() ? &m_diDebug.Entries()[m_sSelEntry] : nullptr;
		{
			const int iTop = fY( m_iInspectorHeadY );
			const CSecureWString swsHead = peEntry ? (_DEC_WS_BEEE9AD2_Entry_ + IndexText( m_sSelEntry ) + CPeFormat::Dot() + CSecureWString( D::TypeName( peEntry->iddDir.Type ) )) : _DEC_WS_2880D0E6_No_record_selected;
			const POINT ptButton = fTop( m_pwButtons[0] );
			const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
			LSW_RECT rHead( m_rInspectorCard.left + iPad, iTop, std::max<LONG>( m_rInspectorCard.left + iPad, ptButton.x - Scale( 12 ) ), iTop + iButtonH );
			Text( _hDc, swsHead.c_str(), rHead, peEntry ? MX_F_BOLD : MX_F_NORMAL, peEntry ? cColors.crText : cColors.crSubtle, uiLine );
		}
		const size_t sTab = m_ptsTabs ? m_ptsTabs->Selected() : SIZE_MAX;
		const int iLeft = m_rInspectorCard.left + iPad;
		const int iRight = m_rInspectorCard.right - iPad;
		const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
		auto fGridTitle = [&]( const CWidget * _pwGrid, const CSecureWString &_swsText ) {
			if ( !_pwGrid || !(::GetWindowLongW( _pwGrid->Wnd(), GWL_STYLE ) & WS_VISIBLE) ) { return; }
			const POINT ptGrid = fTop( _pwGrid );
			RECT rGrid = {};
			::GetWindowRect( _pwGrid->Wnd(), &rGrid );
			Text( _hDc, _swsText.c_str(), LSW_RECT( ptGrid.x, ptGrid.y - iTitleH, ptGrid.x + (rGrid.right - rGrid.left), ptGrid.y - Scale( 4 ) ), MX_F_BOLD, cColors.crText, uiLine );
		};
		auto fNote = [&]( int _iTop, const CSecureWString &_swsText, COLORREF _crColor, int _iLines ) {
			if ( _swsText.empty() ) { return; }
			LSW_RECT rNote( iLeft, fY( _iTop ), iRight, fY( _iTop ) + (iSmallH + Scale( 3 )) * _iLines );
			Text( _hDc, _swsText.c_str(), rNote, MX_F_SMALL, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS );
		};
		auto fTabLabel = [&]( const CSecureWString &_swsText ) {
			LSW_RECT rLabel( m_ptTabLabel.x, fY( m_ptTabLabel.y ), m_ptTabLabel.x + Scale( 140 ), fY( m_ptTabLabel.y ) + m_iCtrlH );
			Text( _hDc, _swsText.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
		};
		if ( sTab == MX_IT_DETAILS && peEntry ) {
			fGridTitle( m_ppgLeft, _DEC_WS_0D3D8537_IMAGE_DEBUG_DIRECTORY );
			fGridTitle( m_ppgRight, _DEC_WS_9BC722A8_Storage );
		}
		else if ( sTab == MX_IT_DECODED && peEntry ) {
			fGridTitle( m_ppgLeft, peEntry->wsDecodedTitle.size() ? CSecureWString( peEntry->wsDecodedTitle ) : CSecureWString( D::TypeName( peEntry->iddDir.Type ) ) );
			CSecureWString swsRightTitle = _DEC_WS_9DE251D5_Symbol_resolution;
			if ( peEntry->iddDir.Type == D::MX_DT_PDB_CHECKSUM ) { swsRightTitle = _DEC_WS_8808B9B9_Checksum_verification; }
			else if ( peEntry->iddDir.Type == D::MX_DT_EMBEDDED_PORTABLE_PDB ) { swsRightTitle = _DEC_WS_3E422863_Embedded_symbols; }
			fGridTitle( m_ppgRight, swsRightTitle );
			if ( m_ptDecoded && (::GetWindowLongW( m_ptDecoded->Wnd(), GWL_STYLE ) & WS_VISIBLE) ) {
				const D::MX_TABLE & tTable = peEntry->tTable;
				CSecureWString swsTable = CSecureWString( tTable.wsTitle ) + CPeFormat::Dot() + CPeFormat::Dec( tTable.sTotal ) + (tTable.sTotal == 1 ? _DEC_WS_FA075FEB__row : _DEC_WS_2C2CF3A4__rows);
				if ( tTable.vRows.size() < tTable.sTotal ) { swsTable += _DEC_WS_CD35119B___first_ + CPeFormat::Dec( tTable.vRows.size() ) + _DEC_WS_FD12E2C4__shown_; }
				Text( _hDc, swsTable.c_str(), LSW_RECT( iLeft, fY( m_iTableTitleY ), iRight, fY( m_iTableTitleY ) + iTitleH ), MX_F_BOLD, cColors.crText, uiLine );
				CSecureWString swsNote;
				size_t sBad = 0;
				for ( auto & aRow : tTable.vRows ) { sBad += aRow.bProblem ? 1 : 0; }
				if ( peEntry->iddDir.Type == D::MX_DT_POGO ) { swsNote = _DEC_WS_12E07920_Contribution_ranges_identify_subdivisions_of_merged_sections__they_are_not_individual_functions_; }
				else if ( peEntry->iddDir.Type == D::MX_DT_EX_DLLCHARACTERISTICS ) { swsNote = _DEC_WS_5CB2601F_These_flags_are_also_reported_on_the_Mitigations_tab_of_the_Load_Configuration_page_; }
				if ( sBad ) { swsNote = CPeFormat::Dec( sBad ) + (sBad == 1 ? _DEC_WS_7E87DDA5__row_is_highlighted_because_it_failed_validation___ : _DEC_WS_C01B6158__rows_are_highlighted_because_they_failed_validation___) + swsNote; }
				fNote( m_iNoteY, swsNote, sBad ? cColors.crWarning : cColors.crSubtle, 2 );
			}
			if ( m_rDiagramCard.right > m_rDiagramCard.left ) { fCard( m_rDiagramCard, cColors.crPanel ); }
		}
		else if ( sTab == MX_IT_FILES ) {
			fCard( m_rIdentityCard, cColors.crPanel );
			fTabLabel( _DEC_WS_12E0A55A_Source_ );
			CSymbolManager::MX_EXPECTED eExp;
			const int iCardPad = Scale( 14 );
			int iY = fY( m_rIdentityCard.top + iCardPad );
			const int iLineH = FontHeight( MX_F_NORMAL ) + Scale( 4 );
			const int iX = m_rIdentityCard.left + iCardPad;
			const int iW = m_rIdentityCard.right - iCardPad;
			if ( !Expected( eExp ) ) {
				Text( _hDc, _DEC_WS_F1445018_No_CodeView_record.c_str(), LSW_RECT( iX, iY, iW, iY + FontHeight( MX_F_BOLD ) ), MX_F_BOLD, cColors.crText, uiLine );
				iY += FontHeight( MX_F_BOLD ) + Scale( 6 );
				Text( _hDc, _DEC_WS_B944B03C_The_image_does_not_identify_a_symbol_file__so_there_is_nothing_to_match_.c_str(), LSW_RECT( iX, iY, iW, iY + iLineH ), MX_F_NORMAL, cColors.crSubtle, uiLine );
			}
			else {
				const CSecureWString swsHead = _DEC_WS_A5FF7BC6_Expected_CodeView_identity + CPeFormat::Dot() + CSecureWString( eExp.wsPdbName );
				Text( _hDc, swsHead.c_str(), LSW_RECT( iX, iY, iW, iY + FontHeight( MX_F_BOLD ) ), MX_F_BOLD, cColors.crText, uiLine );
				iY += FontHeight( MX_F_BOLD ) + Scale( 6 );
				std::vector<std::pair<CSecureWString, CSecureWString>> vLines;
				if ( eExp.ui32Format == CPdbFile::MX_F_MSF2 ) { vLines.push_back( { _DEC_WS_2C7983E2_Signature, CPeFormat::Hex( eExp.ui32Signature, 8 ) } ); }
				else { vLines.push_back( { _DEC_WS_1DFA2206_GUID, CSecureWString( D::GuidText( eExp.ui8Guid ) ) } ); }
				vLines.push_back( eExp.ui32Format == CPdbFile::MX_F_PORTABLE ? std::make_pair( _DEC_WS_948FB00C_Stamp, CPeFormat::Hex( eExp.ui32Stamp, 8 ) ) : std::make_pair( _DEC_WS_997D5652_Age, CPeFormat::Dec( eExp.ui32Age ) ) );
				vLines.push_back( { _DEC_WS_CC36C085_Symbol_store_key, CSecureWString( eExp.wsKey ) } );
				vLines.push_back( { _DEC_WS_1447606F_Recorded_path, eExp.wsRecordedPath.size() ? CSecureWString( eExp.wsRecordedPath ) : CPeFormat::Dash() } );
				int iLabW = 0;
				for ( auto & aLine : vLines ) { iLabW = std::max( iLabW, TextWidth( _hDc, aLine.first.c_str(), MX_F_SMALL ) ); }
				for ( auto & aLine : vLines ) {
					Text( _hDc, aLine.first.c_str(), LSW_RECT( iX, iY, iX + iLabW, iY + iLineH ), MX_F_SMALL, cColors.crSubtle, uiLine );
					Text( _hDc, aLine.second.c_str(), LSW_RECT( iX + iLabW + Scale( 12 ), iY, iW, iY + iLineH ), MX_F_MONO, cColors.crText, uiLine );
					iY += iLineH;
				}
			}
			std::vector<std::pair<CSecureWString, COLORREF>> vNotes;
			if ( m_swsSymbolMessage.size() ) { vNotes.push_back( { m_swsSymbolMessage, m_pssSearch ? cColors.crText : (m_bSymbolError ? cColors.crWarning : cColors.crGood) } ); }
			if ( m_sSelCandidate < m_vCandidates.size() ) {
				const M::MX_CANDIDATE & cCand = m_vCandidates[m_sSelCandidate];
				vNotes.push_back( { CSecureWString( M::SourceName( cCand.ui32Source ) ) + _DEC_WS_5F1EEC4E___ + CSecureWString( cCand.wsSourceText ), cColors.crSubtle } );
				vNotes.push_back( { (cCand.bLoadable ? _DEC_WS_192F634F_Load_permitted__ : _DEC_WS_71A90977_Load_rejected__) + CSecureWString( cCand.wsDetails ), cCand.bLoadable ? cColors.crGood : cColors.crBad } );
			}
			if ( m_pssSymbols && m_pssSymbols->wsWarning.size() ) { vNotes.push_back( { CSecureWString( m_pssSymbols->wsWarning ), cColors.crSubtle } ); }
			for ( size_t I = 0; I < m_vLog.size() && vNotes.size() < 7; ++I ) { vNotes.push_back( { CSecureWString( m_vLog[I] ), cColors.crSubtle } ); }
			int iNoteY = m_iNoteY;
			for ( auto & aNote : vNotes ) {
				Text( _hDc, aNote.first.c_str(), LSW_RECT( iLeft, fY( iNoteY ), iRight, fY( iNoteY ) + iSmallH + Scale( 2 ) ), MX_F_SMALL, aNote.second, uiLine );
				iNoteY += iSmallH + Scale( 3 );
			}
		}
		else if ( sTab == MX_IT_BROWSER ) {
			fTabLabel( _DEC_WS_2AFBB7F7_Kind_ );
			CSecureWString swsNote;
			COLORREF crNote = cColors.crSubtle;
			if ( !m_pssSymbols ) { swsNote = _DEC_WS_60909736_No_symbols_are_loaded_for_this_image___Find_and_load_the_matching_PDB_on_the_Symbol_Files_tab__loaded_symbols_are_shared_with_the_rest_of_MHS_X_; }
			else {
				swsNote = CPeFormat::Dec( m_vShownSymbols.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_pssSymbols->vSymbols.size() ) + _DEC_WS_DEBB2FC4__symbols;
				if ( m_vShownSymbols.size() >= 100000 ) { swsNote += _DEC_WS_DB00BA6C___the_first_100_000_matches__refine_the_filter_; }
				if ( m_vShownSymbols.size() > 20000 ) { swsNote += _DEC_WS_F205380F___names_are_shown_decorated_for_large_lists; }
				swsNote += _DEC_WS_B6186031____Sizes_marked_ + CSecureWString( 1, wchar_t( 0x2248 ) ) + _DEC_WS_89051741__are_inferred_from_the_exception_table__ + CPeFormat::Dash() + _DEC_WS_2CE0EE4E__means_the_symbol_record_gives_no_size_;
				if ( m_pssSymbols->wsWarning.size() ) {
					swsNote += _DEC_WS_EF331695___ + CSecureWString( m_pssSymbols->wsWarning );
					crNote = cColors.crWarning;
				}
			}
			fNote( m_iNoteY, swsNote, crNote, 2 );
		}
		else if ( sTab == MX_IT_RAW ) { fTabLabel( _DEC_WS_0C781F32_Scope_ ); }
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeDebugPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeDebugPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			auto fLower = [&]( CWidget * _pwEdit ) {
				CSecureWString swsText = ControlText( _pwEdit );
				while ( swsText.size() && swsText.back() == L' ' ) { swsText.pop_back(); }
				while ( swsText.size() && swsText.front() == L' ' ) { swsText.erase( swsText.begin() ); }
				for ( auto & aChar : swsText ) {
					if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar + 32 ); }
				}
				return swsText;
			};
			auto fRefresh = [&]() {
				ApplyFilter();
				UpdateInspector();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			};
			const D::MX_ENTRY * peEntry = m_sSelEntry < m_diDebug.Entries().size() ? &m_diDebug.Entries()[m_sSelEntry] : nullptr;
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_swsFilter = fLower( m_pwFilter );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TYPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const uint32_t ui32Sel = fSel( m_pwType, uint32_t( m_vTypeChoices.size() ), 0 );
						m_ui32TypeFilter = (ui32Sel && ui32Sel <= m_vTypeChoices.size()) ? m_vTypeChoices[ui32Sel-1] : 0xFFFFFFFF;
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_LOCATION : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Location = fSel( m_pwLocation, MX_LF_NONE, MX_LF_ALL );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32AddressMode = fSel( m_pwAddresses, MX_AM_PREFERRED_VA, MX_AM_RVA );
						FillList();
						FillSymbols();
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SOURCE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) { m_ui32Sources = fSel( m_pwSource, M::MX_SS_ALL, M::MX_SS_LOCAL ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SYMBOL_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_swsSymbolFilter = fLower( m_pwSymbolFilter );
						FillSymbols();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_KIND : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Kind = fSel( m_pwKind, CPdbFile::MX_SK_TOTAL, 0 );
						FillSymbols();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SCOPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32RawScope = fSel( m_pwScope, MX_RS_PAYLOAD, MX_RS_BOTH );
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				default : {}
			}
			if ( _wCtrlCode != BN_CLICKED ) { return LSW_H_CONTINUE; }
			switch ( _wId ) {
				case MX_CI_DIRECTORY_IN_HEX : {
					uint64_t ui64Off = 0;
					if ( m_fOnAction && m_diDebug.DirectoryOffset( ui64Off ) ) { m_fOnAction( MX_A_RECORD_IN_HEX, ui64Off, std::max<uint32_t>( m_diDebug.DirectorySize(), 1 ) ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_RECORD_IN_HEX : {
					if ( m_fOnAction && peEntry && peEntry->bRecordFile ) { m_fOnAction( MX_A_RECORD_IN_HEX, peEntry->ui64RecordOffset, D::MX_ENTRY_SIZE ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_DATA_IN_HEX : {
					if ( m_fOnAction && peEntry && peEntry->bPayloadFile && peEntry->iddDir.SizeOfData ) { m_fOnAction( MX_A_DATA_IN_HEX, peEntry->ui64PayloadOffset, peEntry->iddDir.SizeOfData ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_EXTRACT : {
					ExtractData( m_sSelEntry );
					return LSW_H_HANDLED;
				}
				case MX_CI_LOCATE : {
					if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_IT_FILES, false ); }
					UpdateInspector();
					Layout();
					return LSW_H_HANDLED;
				}
				case MX_CI_RANGE_IN_HEX : {}				MX_FALLTHROUGH
				case MX_CI_DISASSEMBLE_RANGE : {
					if ( !m_fOnAction || !peEntry || m_sSelRow >= peEntry->tTable.vRows.size() || !m_ppoPeObject ) { return LSW_H_HANDLED; }
					const D::MX_ROW & rRow = peEntry->tTable.vRows[m_sSelRow];
					uint64_t ui64Off = 0;
					if ( !rRow.bRange || rRow.bProblem || !m_ppoPeObject->RvaToFileOffset( rRow.ui32Rva, ui64Off ) ) { return LSW_H_HANDLED; }
					uint64_t ui64Size = std::max<uint32_t>( rRow.ui32Size, 1 );
					const size_t sSect = m_diDebug.SectionForRva( rRow.ui32Rva );
					if ( sSect < m_ppoPeObject->Sections().size() ) {
						const auto & aSect = m_ppoPeObject->Sections()[sSect];
						const uint64_t ui64RawEnd = uint64_t( aSect.PointerToRawData ) + aSect.SizeOfRawData;
						if ( ui64Off < ui64RawEnd ) { ui64Size = std::max<uint64_t>( std::min( ui64Size, ui64RawEnd - ui64Off ), 1 ); }
					}
					m_fOnAction( _wId == MX_CI_DISASSEMBLE_RANGE ? MX_A_DISASSEMBLE : MX_A_RANGE_IN_HEX, ui64Off, ui64Size );
					return LSW_H_HANDLED;
				}
				case MX_CI_FIND_SYMBOLS : {
					FindSymbols( m_ui32Sources, false );
					return LSW_H_HANDLED;
				}
				case MX_CI_LOAD_SELECTED : {
					LoadCandidate( m_sSelCandidate );
					return LSW_H_HANDLED;
				}
				case MX_CI_UNLOAD : {
					if ( m_ppoPeObject && M::Instance().Unload( m_ppoPeObject->GetPath() ) ) {
						m_swsSymbolMessage = _DEC_WS_97E35798_The_symbols_were_released_;
						m_bSymbolError = false;
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADD_FILE : {
					AddFile();
					return LSW_H_HANDLED;
				}
				case MX_CI_SYMBOL_IN_HEX : {}			MX_FALLTHROUGH
				case MX_CI_DISASSEMBLE_SYMBOL : {
					if ( !m_fOnAction || !m_pssSymbols || m_sSelSymbol >= m_pssSymbols->vSymbols.size() || !m_ppoPeObject ) { return LSW_H_HANDLED; }
					const CPdbFile::MX_SYMBOL & sSym = m_pssSymbols->vSymbols[m_sSelSymbol];
					uint64_t ui64Off = 0;
					if ( !m_ppoPeObject->RvaToFileOffset( sSym.ui32Rva, ui64Off ) ) { return LSW_H_HANDLED; }
					uint64_t ui64Size = sSym.bSizeKnown ? sSym.ui32Size : (m_sSelSymbol < m_vInferredSizes.size() ? m_vInferredSizes[m_sSelSymbol] : 0);
					ui64Size = std::max<uint64_t>( ui64Size, 1 );
					m_fOnAction( _wId == MX_CI_DISASSEMBLE_SYMBOL ? MX_A_DISASSEMBLE : MX_A_RANGE_IN_HEX, ui64Off, ui64Size );
					return LSW_H_HANDLED;
				}
				default : {}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_TIMER.
	 **/
	CWidget::LSW_HANDLED CPeDebugPage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_SEARCH_TIMER ) { return LSW_H_CONTINUE; }
		try {
			if ( !m_pssSearch ) { ::KillTimer( Wnd(), MX_SEARCH_TIMER ); }
			else { CollectSearch( m_pssSearch->bDone ); }
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDebugPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDebugPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
