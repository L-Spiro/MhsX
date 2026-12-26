#include "MXPeValidationPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"
#include "MXPeSignatureTrust.h"
#include "MXPeValidationExportDialog.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <cstring>
#include <set>

namespace mx {

	namespace {

		typedef CPeValidation											V;

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													Arrow() { return CSecureWString( 1, wchar_t( 0x2192 ) ); }

		CSecureWString													Hex8( uint64_t _ui64Value ) { return CPeFormat::Hex( _ui64Value, 8 ); }

		std::wstring													Lower( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

		std::wstring													Trimmed( const std::wstring &_wsText ) {
			size_t sStart = 0, sEnd = _wsText.size();
			while ( sStart < sEnd && (_wsText[sStart] == L' ' || _wsText[sStart] == L'\t') ) { ++sStart; }
			while ( sEnd > sStart && (_wsText[sEnd-1] == L' ' || _wsText[sEnd-1] == L'\t') ) { --sEnd; }
			return _wsText.substr( sStart, sEnd - sStart );
		}

		std::vector<uint8_t>											Utf8( const std::wstring &_wsText, bool _bBom ) {
			std::vector<uint8_t> vRet;
			if ( _bBom ) { vRet = { 0xEF, 0xBB, 0xBF }; }
			if ( _wsText.empty() ) { return vRet; }
			const int iSrc = int( std::min<size_t>( _wsText.size(), 0x7FFFFFFF ) );
			const int iLen = ::WideCharToMultiByte( CP_UTF8, 0, _wsText.data(), iSrc, NULL, 0, NULL, NULL );
			if ( iLen > 0 ) {
				const size_t sStart = vRet.size();
				vRet.resize( sStart + size_t( iLen ) );
				::WideCharToMultiByte( CP_UTF8, 0, _wsText.data(), iSrc, reinterpret_cast<char *>(vRet.data() + sStart), iLen, NULL, NULL );
			}
			return vRet;
		}

		uint64_t														StatusRank( uint8_t _ui8Status ) {
			switch ( _ui8Status ) {
				case V::MX_S_ERROR : { return 0; }
				case V::MX_S_WARNING : { return 1; }
				case V::MX_S_INFO : { return 2; }
				case V::MX_S_NOT_EVALUATED : { return 3; }
				case V::MX_S_PASSED : { return 4; }
				default : { return 5; }
			}
		}

		const uint8_t													g_ui8TileOrder[V::MX_S_TOTAL] = { V::MX_S_ERROR, V::MX_S_WARNING, V::MX_S_INFO, V::MX_S_PASSED, V::MX_S_NOT_EVALUATED, V::MX_S_NOT_APPLICABLE };

	}	// namespace

	// == Functions.
	CPeValidationPage::~CPeValidationPage() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Sets the PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeValidationPage::SetPeObject( const CPeObject * _poPeObject ) {
		StopJob();
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_rReport = V::MX_REPORT();
			m_bHasReport = false;
			m_bOutdated = false;
			m_bWatch = false;
			m_sSel = SIZE_MAX;
			m_bKeep = false;
			m_vShown.clear();
			m_swsMessage.clear();
			m_bMessageError = false;
			if ( !m_ptResults && !CreateChildren() ) { return false; }
			FillResults();
			UpdateDetails();
			UpdateButtons();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Starts validation with the selected profile the first time the page is shown.
	 **/
	void CPeValidationPage::EnsureValidated() {
		if ( m_bOutdated && !m_spJob ) { Layout(); }
		if ( m_bHasReport || m_spJob ) { return; }
		RunValidation();
	}

	/**
	 * Starts validation with the selected profile, cancelling a run in progress.
	 **/
	void CPeValidationPage::RunValidation() {
		if ( !m_ppoPeObject || m_ppoPeObject->GetPath().empty() ) { return; }
		if ( m_spJob ) {
			m_spJob->abCancel = true;
			m_bRestart = true;
			return;
		}
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		if ( m_sSel < m_rReport.vResults.size() ) {
			const V::MX_RESULT & rRes = m_rReport.vResults[m_sSel];
			m_rkKeep.ui32Rule = rRes.ui32Rule;
			m_rkKeep.wsFinding = rRes.wsFinding;
			m_rkKeep.wsField = rRes.wsField;
			m_rkKeep.ui64Offset = rRes.bOffset ? rRes.ui64Offset : UINT64_MAX;
			m_bKeep = true;
		}
		try {
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			spJob->wsPath = m_ppoPeObject->GetPath();
			spJob->ui8Profile = m_ui8Profile;
			{
				const auto & vProfiles = CPeDependencies::Profiles();
				if ( vProfiles.size() ) { spJob->eEnv = vProfiles[0]; }
			}
			m_bWatch = FileStamp( m_ui64WatchSize, m_ui64WatchTime );
			m_bOutdated = false;
			m_tThread = std::thread( [spJob]() {
				try {
					CPeObject poLocal;
					if ( !poLocal.LoadImageFromFile( spJob->wsPath.c_str() ) ) {
						spJob->wsError = _DEC_WS_A66CB034_The_file_could_not_be_opened_again_for_validation___It_may_have_been_moved__deleted__or_locked_;
					}
					else {
						V::MX_OPTIONS oOptions;
						oOptions.ui8Profile = spJob->ui8Profile;
						oOptions.thTrust = &CPeSignatureTrust::Evaluate;
						oOptions.sSignatureSettings.ui32Policy = CPeSignatures::MX_P_AUTHENTICODE;
						oOptions.sSignatureSettings.ui32Revocation = CPeSignatures::MX_RV_CACHE;
						MX_JOB * pjJob = spJob.get();
						oOptions.fDependencies = [pjJob]( const std::atomic<bool> &_abCancel, CPeDependencies::MX_RESULT &_rDeps ) {
							CPeDependencies dDeps;
							return dDeps.Analyze( pjJob->wsPath, pjJob->eEnv, true, _abCancel, _rDeps );
						};
						spJob->bOk = V::Run( poLocal, oOptions, spJob->abCancel, spJob->aui32Progress, spJob->rReport );
					}
				}
				catch ( ... ) {
					spJob->bOk = false;
					if ( spJob->wsError.empty() ) { spJob->wsError = _DEC_WS_A473EAE1_Validation_stopped_because_of_an_internal_error_; }
				}
				spJob->abDone = true;
			} );
			m_spJob = spJob;
			m_swsMessage.clear();
			::SetTimer( Wnd(), MX_JOB_TIMER, 80, NULL );
		}
		catch ( ... ) {
			SetMessage( _DEC_WS_18985F0E_Validation_could_not_be_started_, true );
			return;
		}
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns the state of validation and the selected result.
	 **/
	CSecureWString CPeValidationPage::StatusText() const {
		if ( m_spJob ) {
			return _DEC_WS_3936D15B_Validating + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( std::min<uint32_t>( m_spJob->aui32Progress.load(), 1000 ) / 10 ) + _DEC_WS_99063BCA__;
		}
		if ( !m_bHasReport ) { return _DEC_WS_D82F2027_Validation_has_not_run; }
		CSecureWString swsRet = CSecureWString( V::ProfileName( m_rReport.ui8Profile ) ) + CPeFormat::Dot() +
			CPeFormat::Dec( m_rReport.sCounts[V::MX_S_ERROR] ) + _DEC_WS_DF42145C__errors + CPeFormat::Dot() +
			CPeFormat::Dec( m_rReport.sCounts[V::MX_S_WARNING] ) + _DEC_WS_6893AF76__warnings + CPeFormat::Dot() +
			CPeFormat::Dec( m_rReport.sCounts[V::MX_S_INFO] ) + _DEC_WS_211AB4F8__information;
		if ( m_bOutdated ) { swsRet += CPeFormat::Dot() + _DEC_WS_AC8F66E1_outdated; }
		if ( m_sSel < m_rReport.vResults.size() ) {
			const V::MX_RESULT & rRes = m_rReport.vResults[m_sSel];
			swsRet += CPeFormat::Dot() + CSecureWString( V::RuleId( rRes.ui32Rule ) ) + _DEC_WS_E96CCF45__ + CSecureWString( V::StatusName( rRes.ui8Status ) );
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the plain-text report of every result.
	 **/
	CSecureWString CPeValidationPage::ToText() const {
		if ( !m_bHasReport ) { return _DEC_WS_AB067809_Validation_has_not_run_; }
		return CSecureWString( V::ReportText( m_rReport, ExportResults( MX_IN_ALL ), V::MX_F_TEXT ) );
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeValidationPage::CreateChildren() {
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
		auto fCombo = [&]( WORD _wId ) { return fNative( LSW_LT_COMBOBOX, _wId, CBS_DROPDOWNLIST | WS_VSCROLL, 0 ); };
		auto fCol = [&]( const CSecureWString &_swsTitle, int _iWidth, bool _bMono, bool _bStretch, bool _bText ) {
			CPeTable::MX_COLUMN cCol;
			cCol.swsTitle = _swsTitle;
			cCol.iWidth = _iWidth;
			cCol.bMono = _bMono;
			cCol.bStretch = _bStretch;
			cCol.bTextSort = _bText;
			return cCol;
		};

		m_pwRun = fButton( MX_CI_RUN, _DEC_WS_4D81B969_Run_Validation );
		m_pwProfile = fCombo( MX_CI_PROFILE );
		m_pwExport = fButton( MX_CI_EXPORT, _DEC_WS_18ED008A_Export_Report + Ellipsis() );
		m_pwShow = fCombo( MX_CI_SHOW );
		m_pwCategory = fCombo( MX_CI_CATEGORY );
		m_pwFind = fNative( LSW_LT_EDIT, MX_CI_FIND, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwClear = fButton( MX_CI_CLEAR, _DEC_WS_2470DE02_Clear );
		if ( !m_pwRun || !m_pwProfile || !m_pwExport || !m_pwShow || !m_pwCategory || !m_pwFind || !m_pwClear ) { return false; }
		fItems( m_pwProfile, { _DEC_WS_EDCB004D_Structural_only, _DEC_WS_D91505B8_Recommended, _DEC_WS_E8A29CBA_Strict___forensic }, m_ui8Profile );
		fItems( m_pwShow, { _DEC_WS_2D6521D7_Findings, _DEC_WS_F674B8B1_All_results, _DEC_WS_3BFD562B_Errors, _DEC_WS_903F8444_Warnings, _DEC_WS_AFE59754_Information, _DEC_WS_64761471_Passed, _DEC_WS_8E46DB3B_Not_evaluated, _DEC_WS_303A9740_Not_applicable }, m_ui32Show );
		{
			std::vector<CSecureWString> vCats = { _DEC_WS_EBF98CA5_All_categories };
			for ( uint8_t I = 0; I < V::MX_C_TOTAL; ++I ) { vCats.push_back( CSecureWString( V::CategoryName( I ) ) ); }
			fItems( m_pwCategory, vCats, 0 );
		}
		::SendMessageW( m_pwFind->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_F7539BD3_Find_rule__field__offset__or_text + Ellipsis() ).c_str()) );

		m_ptResults = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_RESULTS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptResults ) { return false; }
		m_ptResults->SetColumns( {
			fCol( _DEC_WS_14C6C425_Result, 130, false, false, false ),
			fCol( _DEC_WS_FF3A7B97_Category, 120, false, false, true ),
			fCol( _DEC_WS_68A42AAA_Finding, 360, false, true, true ),
			fCol( _DEC_WS_7A0DC64C_File_Offset, 110, true, false, false ),
			fCol( _DEC_WS_E6EA03F2_Rule, 80, true, false, false ),
		} );
		m_ptResults->SetSortable( true );
		m_ptResults->SetMultiSelect( true );
		m_ptResults->SetEmptyText( _DEC_WS_803E3B23_No_results_match_the_filters_ );
		m_ptResults->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating ) { return; }
			try {
				SelectResult( size_t( _ui32Id ), false );
			}
			catch ( ... ) {}
		} );
		m_ptResults->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				GoToPage( size_t( _ui32Id ) );
			}
			catch ( ... ) {}
		} );
		m_ptResults->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ResultMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		m_pwListNav[0] = fButton( MX_CI_PREV, _DEC_WS_FBB9FF8A_Previous );
		m_pwListNav[1] = fButton( MX_CI_NEXT, _DEC_WS_A41DBF02_Next );
		m_ppgDetails = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_DETAILS ), this );
		if ( !m_pwListNav[0] || !m_pwListNav[1] || !m_ppgDetails ) { return false; }
		{
			const CSecureWString swsTexts[6] = { _DEC_WS_FBB9FF8A_Previous, _DEC_WS_A41DBF02_Next, _DEC_WS_5078F83D_Go_to_Page, _DEC_WS_554014B7_Open_in_Hex, _DEC_WS_ED8814BC_Copy, _DEC_WS_9542E4FA_Export_Details + Ellipsis() };
			const WORD wIds[6] = { MX_CI_PREV, MX_CI_NEXT, MX_CI_GO_TO, MX_CI_OPEN_HEX, MX_CI_COPY, MX_CI_EXPORT_DETAILS };
			for ( size_t I = 0; I < 6; ++I ) {
				m_pwDetailButtons[I] = fButton( wIds[I], swsTexts[I] );
				if ( !m_pwDetailButtons[I] ) { return false; }
			}
		}
		::SetTimer( Wnd(), MX_WATCH_TIMER, 1500, NULL );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeValidationPage::Layout() {
		if ( !m_ptResults || !m_ppgDetails || !m_pwDetailButtons[5] ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const int iBoldH = FontHeight( MX_F_BOLD );
		m_vLabels.clear();
		m_vLinks.clear();
		m_vTiles.clear();
		m_rProgress = LSW_RECT();
		HDC hDc = ::GetDC( Wnd() );
		auto fTextW = [&]( const CSecureWString &_swsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _swsText.c_str(), _fFont ) : int( _swsText.size() ) * Scale( 7 ); };
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		HDWP hDwp = ::BeginDeferWindowPos( 24 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) { hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		auto fShow = [&]( CWidget * _pwControl, bool _bShow ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const bool bVisible = (::GetWindowLongW( _pwControl->Wnd(), GWL_STYLE ) & WS_VISIBLE) != 0;
			if ( bVisible != _bShow ) { ::ShowWindow( _pwControl->Wnd(), _bShow ? SW_SHOW : SW_HIDE ); }
		};
		auto fLabel = [&]( int _iX, int _iY, int _iW, int _iH, const CSecureWString &_swsText, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			MX_LABEL lLabel;
			lLabel.iX = _iX;
			lLabel.iY = _iY;
			lLabel.iW = _iW;
			lLabel.iH = _iH;
			lLabel.swsText = _swsText;
			lLabel.fFont = _fFont;
			lLabel.crColor = _crColor;
			lLabel.uiFormat = _uiFormat;
			m_vLabels.push_back( lLabel );
		};
		auto fNote = [&]( int _iX, int &_iY, int _iW, const CSecureWString &_swsText, COLORREF _crColor, MX_FONTS _fFont ) {
			if ( _swsText.empty() ) { return; }
			int iH = FontHeight( _fFont );
			if ( hDc ) {
				LSW_SELECTOBJECT soFont( hDc, Font( _fFont ) );
				RECT rCalc = { 0, 0, std::max( _iW, 1 ), 10 };
				::DrawTextW( hDc, _swsText.c_str(), int( _swsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
				iH = std::max( int( rCalc.bottom - rCalc.top ), FontHeight( _fFont ) );
			}
			fLabel( _iX, _iY, _iW, iH, _swsText, _fFont, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			_iY += iH + Scale( 6 );
		};

		int iY = iSummaryBottom + Scale( 14 );
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const int iRowY = iY + iPad;
			int iX = iLeft;
			const int iRunW = std::max( ButtonWidth( m_pwRun ), fTextW( _DEC_WS_4D81B969_Run_Validation, MX_F_NORMAL ) + Scale( 24 ) );
			fPlace( m_pwRun, iX, iRowY, iRunW, iButtonH );
			iX += iRunW + Scale( 16 );
			const CSecureWString swsProfile = _DEC_WS_7D461E52_Profile_;
			const int iProfLab = fTextW( swsProfile, MX_F_NORMAL ) + Scale( 8 );
			fLabel( iX, iRowY, iProfLab, iButtonH, swsProfile, MX_F_NORMAL, cColors.crText, 0 );
			iX += iProfLab;
			fPlace( m_pwProfile, iX, iRowY + (iButtonH - m_iCtrlH) / 2, Scale( 170 ), Scale( 300 ) );
			iX += Scale( 170 ) + Scale( 16 );
			const int iExportW = ButtonWidth( m_pwExport );
			fPlace( m_pwExport, iRight - iExportW, iRowY, iExportW, iButtonH );
			int iNext = iRowY + iButtonH + Scale( 8 );
			if ( m_spJob ) {
				const uint32_t ui32Prog = std::min<uint32_t>( m_spJob->aui32Progress.load(), 1000 );
				m_rProgress = LSW_RECT( iLeft, iNext + Scale( 4 ), iRight, iNext + Scale( 10 ) );
				iNext += Scale( 16 );
				fLabel( iLeft, iNext, iRight - iLeft, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_3936D15B_Validating + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( ui32Prog / 10 ) +
					_DEC_WS_E15AA55D_____The_file_is_read_but_never_executed__and_dependencies_are_located_but_never_loaded_, MX_F_SMALL, cColors.crSubtle, 0 );
				iNext += FontHeight( MX_F_SMALL ) + Scale( 4 );
			}
			else {
				CSecureWString swsState;
				COLORREF crState = cColors.crSubtle;
				if ( !m_bHasReport ) { swsState = _DEC_WS_8321B33E_Validation_has_not_run_yet___Click_Run_Validation_to_check_this_file__it_is_never_executed_; }
				else if ( m_bOutdated ) {
					swsState = _DEC_WS_F27D0429_The_file_changed_on_disk_after_validation_ran___These_results_are_outdated__run_validation_again_;
					crState = cColors.crWarning;
				}
				else if ( !m_rReport.bComplete ) {
					swsState = m_rReport.bCancelled ? _DEC_WS_823DA6CA_Validation_was_cancelled__checks_that_did_not_run_are_not_listed_ : _DEC_WS_839DA4D3_Validation_did_not_complete_;
					crState = cColors.crWarning;
				}
				else if ( m_rReport.ui8Profile != m_ui8Profile ) {
					swsState = _DEC_WS_597F584F_These_results_were_produced_by_the_ + CSecureWString( V::ProfileName( m_rReport.ui8Profile ) ) + _DEC_WS_64F7F1EC__profile___Run_validation_again_to_apply_the_ +
						CSecureWString( V::ProfileName( m_ui8Profile ) ) + _DEC_WS_9F30E11D__profile_;
				}
				else {
					swsState = CSecureWString( V::ProfileName( m_rReport.ui8Profile ) ) + _DEC_WS_806FC84E__profile + CPeFormat::Dot() + CPeFormat::Dec( m_rReport.vRules.size() ) + _DEC_WS_F9D6CAB4__rules +
						CPeFormat::Dot() + CPeFormat::Dec( m_rReport.vResults.size() ) + _DEC_WS_9E9B8655__results + CPeFormat::Dot() + CSecureWString( CPeFormat::DateText( uint32_t( m_rReport.i64Time ) ) );
				}
				fNote( iLeft, iNext, iRight - iLeft, swsState, crState, MX_F_SMALL );
			}
			m_rToolCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad - Scale( 6 ) );
			iY = m_rToolCard.bottom + iGap;
		}
		{
			const int iTileGap = Scale( 10 );
			const int iTileW = std::max( (iWidth - iTileGap * 5) / 6, Scale( 80 ) );
			const int iTileH = FontHeight( MX_F_TITLE ) + FontHeight( MX_F_SMALL ) + Scale( 18 );
			int iX = iMargin, iRowY = iY;
			for ( size_t I = 0; I < V::MX_S_TOTAL; ++I ) {
				if ( iX > iMargin && iX + iTileW > iMargin + iWidth + Scale( 2 ) ) {
					iX = iMargin;
					iRowY += iTileH + iTileGap;
				}
				MX_TILE tTile;
				tTile.rRect = LSW_RECT( iX, iRowY, iX + iTileW, iRowY + iTileH );
				tTile.ui8Status = g_ui8TileOrder[I];
				m_vTiles.push_back( tTile );
				iX += iTileW + iTileGap;
			}
			iY = iRowY + iTileH + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			int iX = iLeft;
			const int iRowY = iY + iPad;
			const CSecureWString swsShow = _DEC_WS_A2FA2774_Show_, swsCat = _DEC_WS_7A9A0AA3_Category_;
			const int iShowLab = fTextW( swsShow, MX_F_NORMAL ) + Scale( 8 );
			const int iCatLab = fTextW( swsCat, MX_F_NORMAL ) + Scale( 8 );
			fLabel( iX, iRowY, iShowLab, m_iCtrlH, swsShow, MX_F_NORMAL, cColors.crText, 0 );
			iX += iShowLab;
			fPlace( m_pwShow, iX, iRowY, Scale( 150 ), Scale( 300 ) );
			iX += Scale( 150 ) + Scale( 16 );
			fLabel( iX, iRowY, iCatLab, m_iCtrlH, swsCat, MX_F_NORMAL, cColors.crText, 0 );
			iX += iCatLab;
			fPlace( m_pwCategory, iX, iRowY, Scale( 160 ), Scale( 360 ) );
			iX += Scale( 160 ) + Scale( 16 );
			int iLineY = iRowY;
			const int iClearW = ButtonWidth( m_pwClear );
			if ( iX + Scale( 180 ) + Scale( 8 ) + iClearW > iRight ) {
				iX = iLeft;
				iLineY = iRowY + m_iCtrlH + Scale( 8 );
			}
			const int iFindW = std::max( iRight - iX - iClearW - Scale( 8 ), Scale( 120 ) );
			fPlace( m_pwFind, iX, iLineY, iFindW, m_iCtrlH );
			fPlace( m_pwClear, iX + iFindW + Scale( 8 ), iLineY + (m_iCtrlH - iButtonH) / 2, iClearW, iButtonH );
			int iEnd = iLineY + std::max( m_iCtrlH, iButtonH );
			if ( m_ui32RuleFilter ) {
				iEnd += Scale( 6 );
				fLabel( iLeft, iEnd, iRight - iLeft, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_5AF7FB85_Showing_only_rule_ + CSecureWString( V::RuleId( m_ui32RuleFilter ) ) + _DEC_WS_E1E89EA7___ +
					CSecureWString( V::RuleTitle( m_rReport, m_ui32RuleFilter ) ) + _DEC_WS_72B01AA4_____Click_Clear_to_show_every_rule_, MX_F_SMALL, cColors.crAccent, 0 );
				iEnd += FontHeight( MX_F_SMALL ) + Scale( 2 );
			}
			m_rFilterCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iEnd + iPad );
			iY = m_rFilterCard.bottom + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			int iNext = iY + iPad;
			const CSecureWString swsHead = _DEC_WS_501EDD88_Results + CPeFormat::Dot() + CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_rReport.vResults.size() ) + _DEC_WS_7F71CE15__shown;
			fLabel( iLeft, iNext, iRight - iLeft, iBoldH + Scale( 2 ), swsHead, MX_F_BOLD, cColors.crText, 0 );
			iNext += iBoldH + Scale( 8 );
			const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptResults->RowCount(), 6, 16 ) );
			fPlace( m_ptResults, iLeft, iNext, iRight - iLeft, iTableH );
			iNext += iTableH + Scale( 10 );
			int iBX = iRight;
			for ( size_t I = 2; I-- > 0; ) {
				const int iW = ButtonWidth( m_pwListNav[I] );
				iBX -= iW;
				fPlace( m_pwListNav[I], iBX, iNext, iW, iButtonH );
				iBX -= Scale( 8 );
			}
			const CSecureWString swsHint = m_swsMessage.size() ? m_swsMessage : _DEC_WS_A8139227_Double_click_a_result_to_open_its_page___Right_click_for_more_;
			const COLORREF crHint = m_swsMessage.size() ? (m_bMessageError ? cColors.crWarning : cColors.crGood) : cColors.crSubtle;
			fLabel( iLeft, iNext, std::max( iBX - iLeft - Scale( 8 ), 0 ), iButtonH, swsHint, MX_F_SMALL, crHint, 0 );
			iNext += iButtonH;
			m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rListCard.bottom + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const int iInner = iRight - iLeft;
			int iNext = iY + iPad;
			const bool bSel = m_sSel < m_rReport.vResults.size();
			fLabel( iLeft, iNext, iInner, iBoldH + Scale( 2 ), _DEC_WS_C72CA2B5_Finding_Details, MX_F_BOLD, cColors.crText, 0 );
			iNext += iBoldH + Scale( 8 );
			if ( !bSel ) {
				fNote( iLeft, iNext, iInner, m_bHasReport ? _DEC_WS_ED12DD16_Select_a_result_to_see_what_was_checked__what_was_found__and_what_to_do_about_it_ :
					_DEC_WS_EC3FE052_Results_appear_here_after_validation_runs_, cColors.crSubtle, MX_F_NORMAL );
				fShow( m_ppgDetails, false );
				for ( auto aButton : m_pwDetailButtons ) { fShow( aButton, false ); }
			}
			else {
				const V::MX_RESULT & rRes = m_rReport.vResults[m_sSel];
				const CSecureWString swsHead = CSecureWString( V::RuleId( rRes.ui32Rule ) ) + _DEC_WS_EF331695___ + CSecureWString( rRes.wsFinding );
				fNote( iLeft, iNext, iInner, swsHead, StatusColor( rRes.ui8Status ), MX_F_BOLD );
				const bool bTwo = iInner >= Scale( 760 );
				const int iColGap = Scale( 24 );
				const int iColW = bTwo ? (iInner - iColGap) * 11 / 20 : iInner;
				const int iRightX = bTwo ? iLeft + iColW + iColGap : iLeft;
				const int iRightW = bTwo ? iInner - iColW - iColGap : iInner;
				fShow( m_ppgDetails, true );
				const int iGridH = std::max( m_ppgDetails->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgDetails, iLeft, iNext, iColW, iGridH );
				int iRightY = bTwo ? iNext : iNext + iGridH + Scale( 12 );
				if ( rRes.wsExplanation.size() ) {
					fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_0EB83CD9_Explanation, MX_F_SMALL, cColors.crSubtle, 0 );
					iRightY += FontHeight( MX_F_SMALL ) + Scale( 4 );
					fNote( iRightX, iRightY, iRightW, CSecureWString( rRes.wsExplanation ), cColors.crText, MX_F_NORMAL );
					iRightY += Scale( 4 );
				}
				if ( rRes.wsAction.size() ) {
					fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_14D4B546_Recommended_action, MX_F_SMALL, cColors.crSubtle, 0 );
					iRightY += FontHeight( MX_F_SMALL ) + Scale( 4 );
					fNote( iRightX, iRightY, iRightW, CSecureWString( rRes.wsAction ), cColors.crText, MX_F_NORMAL );
					iRightY += Scale( 4 );
				}
				const int iCardH = FontHeight( MX_F_BOLD ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
				if ( rRes.ui32Prereq ) {
					fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_8D476FAE_Not_evaluated_because_of, MX_F_SMALL, cColors.crSubtle, 0 );
					iRightY += FontHeight( MX_F_SMALL ) + Scale( 4 );
					const size_t sPre = FirstOfRule( rRes.ui32Prereq );
					MX_LINK lLink;
					lLink.rRect = LSW_RECT( iRightX, iRightY, iRightX + iRightW, iRightY + iCardH );
					lLink.sResult = sPre;
					lLink.swsTitle = CSecureWString( V::RuleId( rRes.ui32Prereq ) ) + _DEC_WS_EF331695___ + CSecureWString( V::RuleTitle( m_rReport, rRes.ui32Prereq ) );
					if ( sPre < m_rReport.vResults.size() ) {
						lLink.ui8Status = m_rReport.vResults[sPre].ui8Status;
						lLink.swsText = CSecureWString( V::StatusName( lLink.ui8Status ) ) + CPeFormat::Dot() + CSecureWString( m_rReport.vResults[sPre].wsFinding );
					}
					else {
						lLink.ui8Status = V::MX_S_NOT_EVALUATED;
						lLink.swsText = _DEC_WS_5EE30A81_The_prerequisite_was_not_part_of_this_run_;
					}
					m_vLinks.push_back( lLink );
					iRightY += iCardH + Scale( 10 );
				}
				const std::vector<size_t> vDeps = rRes.ui8Status != V::MX_S_PASSED ? Dependents( rRes.ui32Rule ) : std::vector<size_t>();
				if ( vDeps.size() ) {
					fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_CAAA6A20_Checks_blocked_by_this_finding__ + CPeFormat::Dec( vDeps.size() ) + _DEC_WS_90B077E1__, MX_F_SMALL, cColors.crSubtle, 0 );
					iRightY += FontHeight( MX_F_SMALL ) + Scale( 4 );
					const size_t sMax = std::min<size_t>( vDeps.size(), 6 );
					const int iHalfW = (iRightW - Scale( 8 )) / 2;
					for ( size_t I = 0; I < sMax; ++I ) {
						const V::MX_RESULT & rDep = m_rReport.vResults[vDeps[I]];
						const int iCX = (I & 1) ? iRightX + iHalfW + Scale( 8 ) : iRightX;
						MX_LINK lLink;
						lLink.rRect = LSW_RECT( iCX, iRightY, iCX + iHalfW, iRightY + iCardH );
						lLink.sResult = vDeps[I];
						lLink.ui8Status = rDep.ui8Status;
						lLink.swsTitle = CSecureWString( V::RuleId( rDep.ui32Rule ) ) + _DEC_WS_EF331695___ + CSecureWString( V::RuleTitle( m_rReport, rDep.ui32Rule ) );
						lLink.swsText = CSecureWString( V::StatusName( rDep.ui8Status ) );
						m_vLinks.push_back( lLink );
						if ( (I & 1) || I + 1 == sMax ) { iRightY += iCardH + Scale( 8 ); }
					}
					if ( vDeps.size() > sMax ) {
						fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_7A5A8805_And_ + CPeFormat::Dec( vDeps.size() - sMax ) +
							_DEC_WS_E20EB9D5__more___Right_click_the_result_and_choose_Show_Related_Findings_, MX_F_SMALL, cColors.crSubtle, 0 );
						iRightY += FontHeight( MX_F_SMALL ) + Scale( 6 );
					}
				}
				iNext = std::max( iNext + iGridH, iRightY ) + Scale( 10 );
				int iBX = iLeft;
				for ( size_t I = 0; I < 6; ++I ) {
					fShow( m_pwDetailButtons[I], true );
					const int iW = ButtonWidth( m_pwDetailButtons[I] );
					if ( iBX > iLeft && iBX + iW > iRight ) {
						iBX = iLeft;
						iNext += iButtonH + Scale( 8 );
					}
					fPlace( m_pwDetailButtons[I], iBX, iNext, iW, iButtonH );
					iBX += iW + Scale( 8 );
				}
				iNext += iButtonH;
			}
			m_rDetailCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rDetailCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Collects the result of a finished run.
	 **/
	void CPeValidationPage::FinishJob() {
		if ( !m_spJob ) {
			::KillTimer( Wnd(), MX_JOB_TIMER );
			return;
		}
		if ( !m_spJob->abDone ) {
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			return;
		}
		::KillTimer( Wnd(), MX_JOB_TIMER );
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		std::shared_ptr<MX_JOB> spJob = m_spJob;
		m_spJob.reset();
		if ( m_bRestart ) {
			m_bRestart = false;
			RunValidation();
			return;
		}
		if ( spJob->wsError.size() && spJob->rReport.vResults.empty() ) {
			SetMessage( CSecureWString( spJob->wsError ), true );
			UpdateButtons();
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			return;
		}
		m_rReport = std::move( spJob->rReport );
		m_bHasReport = true;
		m_sSel = SIZE_MAX;
		size_t sKeep = SIZE_MAX;
		if ( m_bKeep ) {
			for ( size_t I = 0; I < m_rReport.vResults.size(); ++I ) {
				const V::MX_RESULT & rRes = m_rReport.vResults[I];
				if ( rRes.ui32Rule != m_rkKeep.ui32Rule ) { continue; }
				if ( sKeep == SIZE_MAX ) { sKeep = I; }
				if ( rRes.wsFinding == m_rkKeep.wsFinding && rRes.wsField == m_rkKeep.wsField && (rRes.bOffset ? rRes.ui64Offset : UINT64_MAX) == m_rkKeep.ui64Offset ) {
					sKeep = I;
					break;
				}
			}
		}
		m_bKeep = false;
		FillResults();
		if ( sKeep == SIZE_MAX && m_vShown.size() ) {
			const std::vector<uint32_t> vIds = m_ptResults ? m_ptResults->RowIds() : std::vector<uint32_t>();
			if ( vIds.size() ) { sKeep = size_t( vIds[0] ); }
		}
		if ( m_rReport.bCancelled ) { SetMessage( _DEC_WS_765FBDF1_Validation_was_cancelled___The_results_of_the_checks_that_ran_are_shown_, true ); }
		else { m_swsMessage.clear(); }
		SelectResult( sKeep, false );
		if ( m_fOnFinished ) { m_fOnFinished(); }
	}

	/**
	 * Stops the running job and waits for the worker.
	 **/
	void CPeValidationPage::StopJob() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		m_spJob.reset();
		m_bRestart = false;
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_JOB_TIMER ); }
	}

	/**
	 * Applies the filters and fills the results table.
	 **/
	void CPeValidationPage::FillResults() {
		if ( !m_ptResults ) { return; }
		const MX_COLORS & cColors = Colors();
		m_vShown.clear();
		for ( size_t I = 0; I < m_rReport.vResults.size(); ++I ) {
			if ( Matches( I ) ) { m_vShown.push_back( I ); }
		}
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sRes : m_vShown ) {
			const V::MX_RESULT & rRes = m_rReport.vResults[sRes];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sRes );
			rRow.vCells = { CSecureWString( V::StatusName( rRes.ui8Status ) ), CSecureWString( V::CategoryName( V::RuleCategory( rRes.ui32Rule ) ) ), CSecureWString( rRes.wsFinding ),
				rRes.bOffset ? Hex8( rRes.ui64Offset ) : CPeFormat::Dash(), CSecureWString( V::RuleId( rRes.ui32Rule ) ) };
			rRow.vSortKeys = { StatusRank( rRes.ui8Status ), V::RuleCategory( rRes.ui32Rule ), 0, rRes.bOffset ? rRes.ui64Offset : UINT64_MAX, rRes.ui32Rule };
			rRow.vIcons = { StatusGlyph( rRes.ui8Status ) };
			rRow.vColors = { StatusColor( rRes.ui8Status ), CLR_INVALID, (rRes.ui8Status == V::MX_S_NOT_APPLICABLE || rRes.ui8Status == V::MX_S_PASSED) ? cColors.crSubtle : CLR_INVALID };
			if ( rRes.ui32Prereq ) { rRow.vNotes = { CSecureWString(), CSecureWString(), _DEC_WS_4C9F7C84___needs_ + CSecureWString( V::RuleId( rRes.ui32Prereq ) ) }; }
			vRows.push_back( rRow );
		}
		m_bUpdating = true;
		m_ptResults->SetRows( vRows );
		if ( m_sSel < m_rReport.vResults.size() && std::find( m_vShown.begin(), m_vShown.end(), m_sSel ) != m_vShown.end() ) { m_ptResults->SetSelectedId( uint32_t( m_sSel ), false ); }
		m_bUpdating = false;
	}

	/**
	 * Fills the details of the selected result.
	 **/
	void CPeValidationPage::UpdateDetails() {
		if ( !m_ppgDetails ) { return; }
		if ( m_sSel >= m_rReport.vResults.size() ) {
			m_ppgDetails->SetGroups( {} );
			return;
		}
		const V::MX_RESULT & rRes = m_rReport.vResults[m_sSel];
		const CSecureWString swsDash = CPeFormat::Dash();
		CPePropertyGrid::MX_GROUP gFind;
		gFind.swsTitle = CSecureWString( V::RuleTitle( m_rReport, rRes.ui32Rule ) );
		gFind.vProperties.push_back( { _DEC_WS_E6EA03F2_Rule, CSecureWString( V::RuleId( rRes.ui32Rule ) ), true } );
		gFind.vProperties.push_back( { _DEC_WS_14C6C425_Result, CSecureWString( V::StatusName( rRes.ui8Status ) ), false } );
		gFind.vProperties.push_back( { _DEC_WS_FF3A7B97_Category, CSecureWString( V::CategoryName( V::RuleCategory( rRes.ui32Rule ) ) ), false } );
		gFind.vProperties.push_back( { _DEC_WS_002F35CB_Field___region, rRes.wsField.size() ? CSecureWString( rRes.wsField ) : swsDash, false } );
		gFind.vProperties.push_back( { _DEC_WS_7DA1C37A_File_offset, rRes.bOffset ? Hex8( rRes.ui64Offset ) : swsDash, true } );
		gFind.vProperties.push_back( { _DEC_WS_2928698A_Field_length, (rRes.bOffset && rRes.ui64Length) ? CSecureWString( CPeFormat::Dec( rRes.ui64Length ) + (rRes.ui64Length == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes) ) : swsDash, false } );
		if ( rRes.bRva ) { gFind.vProperties.push_back( { _DEC_WS_6F2208C7_Referenced_RVA, Hex8( rRes.ui32Rva ), true } ); }
		gFind.vProperties.push_back( { _DEC_WS_96CD93E0_Observed, rRes.wsObserved.size() ? CSecureWString( rRes.wsObserved ) : swsDash, true } );
		gFind.vProperties.push_back( { _DEC_WS_A916DA92_Expected, rRes.wsExpected.size() ? CSecureWString( rRes.wsExpected ) : swsDash, true } );
		uint64_t ui64Target = UINT64_MAX;
		const uint8_t ui8Page = RelatedPage( rRes, ui64Target );
		gFind.vProperties.push_back( { _DEC_WS_9CABBEC3_Related_page, ui8Page != V::MX_PG_NONE ? CSecureWString( V::PageName( ui8Page ) ) : swsDash, false } );
		if ( rRes.ui32Prereq ) { gFind.vProperties.push_back( { _DEC_WS_5DA579C0_Prerequisite, CSecureWString( V::RuleId( rRes.ui32Prereq ) ) + _DEC_WS_E96CCF45__ + CSecureWString( V::RuleTitle( m_rReport, rRes.ui32Prereq ) ), false } ); }
		m_ppgDetails->SetGroups( { gFind } );
	}

	/**
	 * Enables the buttons and updates their text.
	 **/
	void CPeValidationPage::UpdateButtons() {
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const bool bSel = m_sSel < m_rReport.vResults.size();
		if ( m_pwRun ) {
			const CSecureWString swsRun = m_spJob ? _DEC_WS_51BAC044_Cancel : _DEC_WS_4D81B969_Run_Validation;
			if ( ControlText( m_pwRun ) != std::wstring( swsRun ) ) { ::SetWindowTextW( m_pwRun->Wnd(), swsRun.c_str() ); }
		}
		fEnable( m_pwRun, m_ppoPeObject != nullptr );
		fEnable( m_pwExport, m_bHasReport );
		const std::vector<uint32_t> vIds = m_ptResults ? m_ptResults->RowIds() : std::vector<uint32_t>();
		size_t sPos = SIZE_MAX;
		for ( size_t I = 0; I < vIds.size(); ++I ) {
			if ( size_t( vIds[I] ) == m_sSel ) {
				sPos = I;
				break;
			}
		}
		const bool bPrev = vIds.size() && (sPos == SIZE_MAX || sPos > 0);
		const bool bNext = vIds.size() && (sPos == SIZE_MAX || sPos + 1 < vIds.size());
		fEnable( m_pwListNav[0], bPrev );
		fEnable( m_pwListNav[1], bNext );
		fEnable( m_pwDetailButtons[0], bPrev );
		fEnable( m_pwDetailButtons[1], bNext );
		uint64_t ui64Target = UINT64_MAX;
		const uint8_t ui8Page = bSel ? RelatedPage( m_rReport.vResults[m_sSel], ui64Target ) : uint8_t( V::MX_PG_NONE );
		if ( m_pwDetailButtons[2] ) {
			const CSecureWString swsGo = ui8Page != V::MX_PG_NONE ? _DEC_WS_923C43F9_Go_to_ + CSecureWString( V::PageName( ui8Page ) ) : _DEC_WS_5078F83D_Go_to_Page;
			if ( ControlText( m_pwDetailButtons[2] ) != std::wstring( swsGo ) ) { ::SetWindowTextW( m_pwDetailButtons[2]->Wnd(), swsGo.c_str() ); }
		}
		fEnable( m_pwDetailButtons[2], ui8Page != V::MX_PG_NONE );
		fEnable( m_pwDetailButtons[3], bSel && m_rReport.vResults[m_sSel].bOffset );
		fEnable( m_pwDetailButtons[4], bSel );
		fEnable( m_pwDetailButtons[5], bSel );
		fEnable( m_pwClear, m_ui32Show != MX_SH_FINDINGS || m_ui32Category < V::MX_C_TOTAL || m_wsFind.size() || m_ui32RuleFilter );
	}

	/**
	 * Selects a result.
	 *
	 * \param _sResult The result, or SIZE_MAX.
	 * \param _bShow If true, the filters are relaxed so the result is visible.
	 **/
	void CPeValidationPage::SelectResult( size_t _sResult, bool _bShow ) {
		m_sSel = _sResult < m_rReport.vResults.size() ? _sResult : SIZE_MAX;
		if ( _bShow && m_sSel != SIZE_MAX && std::find( m_vShown.begin(), m_vShown.end(), m_sSel ) == m_vShown.end() ) {
			const V::MX_RESULT & rRes = m_rReport.vResults[m_sSel];
			if ( !StatusShown( rRes.ui8Status ) ) { m_ui32Show = MX_SH_ALL; }
			if ( m_ui32Category < V::MX_C_TOTAL && m_ui32Category != V::RuleCategory( rRes.ui32Rule ) ) { m_ui32Category = V::MX_C_TOTAL; }
			if ( m_ui32RuleFilter && m_ui32RuleFilter != rRes.ui32Rule ) { m_ui32RuleFilter = 0; }
			FillResults();
			if ( std::find( m_vShown.begin(), m_vShown.end(), m_sSel ) == m_vShown.end() ) {
				m_wsFind.clear();
				FillResults();
			}
			SyncFilters();
		}
		if ( m_ptResults && m_sSel != SIZE_MAX ) {
			m_bUpdating = true;
			m_ptResults->SetSelectedId( uint32_t( m_sSel ), false );
			m_bUpdating = false;
		}
		UpdateDetails();
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Selects the previous or next visible result.
	 *
	 * \param _iDir -1 or 1.
	 **/
	void CPeValidationPage::Step( int _iDir ) {
		if ( !m_ptResults ) { return; }
		const std::vector<uint32_t> vIds = m_ptResults->RowIds();
		if ( vIds.empty() ) { return; }
		size_t sPos = SIZE_MAX;
		for ( size_t I = 0; I < vIds.size(); ++I ) {
			if ( size_t( vIds[I] ) == m_sSel ) {
				sPos = I;
				break;
			}
		}
		size_t sNew = 0;
		if ( sPos == SIZE_MAX ) { sNew = _iDir < 0 ? vIds.size() - 1 : 0; }
		else if ( _iDir < 0 ) {
			if ( sPos == 0 ) { return; }
			sNew = sPos - 1;
		}
		else {
			if ( sPos + 1 >= vIds.size() ) { return; }
			sNew = sPos + 1;
		}
		SelectResult( size_t( vIds[sNew] ), false );
	}

	/**
	 * Determines whether a status passes the Show filter.
	 *
	 * \param _ui8Status The status.
	 * \return Returns true if the status is shown.
	 **/
	bool CPeValidationPage::StatusShown( uint8_t _ui8Status ) const {
		switch ( m_ui32Show ) {
			case MX_SH_FINDINGS : { return _ui8Status == V::MX_S_ERROR || _ui8Status == V::MX_S_WARNING || _ui8Status == V::MX_S_INFO || _ui8Status == V::MX_S_NOT_EVALUATED; }
			case MX_SH_ERRORS : { return _ui8Status == V::MX_S_ERROR; }
			case MX_SH_WARNINGS : { return _ui8Status == V::MX_S_WARNING; }
			case MX_SH_INFO : { return _ui8Status == V::MX_S_INFO; }
			case MX_SH_PASSED : { return _ui8Status == V::MX_S_PASSED; }
			case MX_SH_NOT_EVALUATED : { return _ui8Status == V::MX_S_NOT_EVALUATED; }
			case MX_SH_NOT_APPLICABLE : { return _ui8Status == V::MX_S_NOT_APPLICABLE; }
			default : { return true; }
		}
	}

	/**
	 * Determines whether a result passes the filters.
	 *
	 * \param _sResult The result.
	 * \return Returns true if the result is shown.
	 **/
	bool CPeValidationPage::Matches( size_t _sResult ) const {
		if ( _sResult >= m_rReport.vResults.size() ) { return false; }
		const V::MX_RESULT & rRes = m_rReport.vResults[_sResult];
		if ( !StatusShown( rRes.ui8Status ) ) { return false; }
		if ( m_ui32Category < V::MX_C_TOTAL && V::RuleCategory( rRes.ui32Rule ) != m_ui32Category ) { return false; }
		if ( m_ui32RuleFilter && rRes.ui32Rule != m_ui32RuleFilter ) { return false; }
		if ( m_wsFind.empty() ) { return true; }
		const std::wstring wsId = Lower( V::RuleId( rRes.ui32Rule ) );
		if ( wsId.find( m_wsFind ) != std::wstring::npos ) { return true; }
		if ( rRes.ui32Prereq && Lower( V::RuleId( rRes.ui32Prereq ) ) == m_wsFind ) { return true; }
		const std::wstring wsFields[9] = { V::CategoryName( V::RuleCategory( rRes.ui32Rule ) ), rRes.wsFinding, rRes.wsField, rRes.wsObserved, rRes.wsExpected, rRes.wsExplanation, rRes.wsAction,
			V::RuleTitle( m_rReport, rRes.ui32Rule ), V::StatusName( rRes.ui8Status ) };
		for ( const auto & aField : wsFields ) {
			if ( Lower( aField ).find( m_wsFind ) != std::wstring::npos ) { return true; }
		}
		if ( rRes.bOffset ) {
			const std::wstring wsOff = Lower( Hex8( rRes.ui64Offset ) );
			if ( wsOff.find( m_wsFind ) != std::wstring::npos ) { return true; }
			const std::wstring wsBare = wsOff.size() > 2 ? wsOff.substr( 2 ) : wsOff;
			std::wstring wsTrim = wsBare;
			while ( wsTrim.size() > 1 && wsTrim[0] == L'0' ) { wsTrim.erase( wsTrim.begin() ); }
			if ( wsTrim == m_wsFind || (m_wsFind.size() > 2 && m_wsFind[0] == L'0' && m_wsFind[1] == L'x' && wsTrim == m_wsFind.substr( 2 )) ) { return true; }
		}
		return false;
	}

	/**
	 * Resets the filters.
	 **/
	void CPeValidationPage::ClearFilters() {
		m_ui32Show = MX_SH_FINDINGS;
		m_ui32Category = V::MX_C_TOTAL;
		m_ui32RuleFilter = 0;
		m_wsFind.clear();
		SyncFilters();
		FillResults();
		UpdateButtons();
		Layout();
	}

	/**
	 * Sets the filter controls from the members.
	 **/
	void CPeValidationPage::SyncFilters() {
		m_bUpdating = true;
		if ( m_pwShow ) { ::SendMessageW( m_pwShow->Wnd(), CB_SETCURSEL, WPARAM( m_ui32Show ), 0 ); }
		if ( m_pwCategory ) { ::SendMessageW( m_pwCategory->Wnd(), CB_SETCURSEL, WPARAM( m_ui32Category < V::MX_C_TOTAL ? m_ui32Category + 1 : 0 ), 0 ); }
		if ( m_pwFind && Lower( Trimmed( ControlText( m_pwFind ) ) ) != m_wsFind ) { ::SetWindowTextW( m_pwFind->Wnd(), m_wsFind.c_str() ); }
		m_bUpdating = false;
	}

	/**
	 * Gets the related page of a result.
	 *
	 * \param _rRes The result.
	 * \param _ui64Target Receives the target on the page.
	 * \return Returns the page (CPeValidation::MX_PAGE).
	 **/
	uint8_t CPeValidationPage::RelatedPage( const CPeValidation::MX_RESULT &_rRes, uint64_t &_ui64Target ) const {
		_ui64Target = _rRes.ui64Target;
		if ( _rRes.ui8Page == V::MX_PG_OVERVIEW && _rRes.bOffset && V::RuleCategory( _rRes.ui32Rule ) == V::MX_C_HEADERS ) {
			_ui64Target = _rRes.ui64Offset;
			return V::MX_PG_STRUCTURE;
		}
		if ( _rRes.ui8Page == V::MX_PG_ENTROPY && _ui64Target == UINT64_MAX && _rRes.bOffset ) { _ui64Target = _rRes.ui64Offset; }
		return _rRes.ui8Page;
	}

	/**
	 * Opens the related page of a result.
	 *
	 * \param _sResult The result.
	 **/
	void CPeValidationPage::GoToPage( size_t _sResult ) {
		if ( _sResult >= m_rReport.vResults.size() || !m_fOnAction ) { return; }
		uint64_t ui64Target = UINT64_MAX;
		const uint8_t ui8Page = RelatedPage( m_rReport.vResults[_sResult], ui64Target );
		if ( ui8Page == V::MX_PG_NONE ) { return; }
		m_fOnAction( MX_A_GO_TO_PAGE, ui8Page, ui64Target );
	}

	/**
	 * Selects the field of a result in Deus Hex Machina.
	 *
	 * \param _sResult The result.
	 **/
	void CPeValidationPage::OpenInHex( size_t _sResult ) {
		if ( _sResult >= m_rReport.vResults.size() || !m_fOnAction ) { return; }
		const V::MX_RESULT & rRes = m_rReport.vResults[_sResult];
		if ( !rRes.bOffset ) { return; }
		m_fOnAction( MX_A_RANGE_IN_HEX, rRes.ui64Offset, std::max<uint64_t>( std::min<uint64_t>( rRes.ui64Length, 0x10000000ULL ), 1 ) );
	}

	/**
	 * Gets the file offset of a result's RVA.
	 *
	 * \param _sResult The result.
	 * \param _ui64Offset Receives the file offset.
	 * \return Returns true if the RVA maps to the file.
	 **/
	bool CPeValidationPage::ReferencedOffset( size_t _sResult, uint64_t &_ui64Offset ) const {
		if ( _sResult >= m_rReport.vResults.size() || !m_ppoPeObject ) { return false; }
		const V::MX_RESULT & rRes = m_rReport.vResults[_sResult];
		if ( !rRes.bRva ) { return false; }
		return m_ppoPeObject->RvaToFileOffset( rRes.ui32Rva, _ui64Offset ) && _ui64Offset < m_ppoPeObject->FileSize();
	}

	/**
	 * Finds the first result of a rule, preferring results that are not Passed.
	 *
	 * \param _ui32Rule The rule.
	 * \return Returns the result, or SIZE_MAX.
	 **/
	size_t CPeValidationPage::FirstOfRule( uint32_t _ui32Rule ) const {
		size_t sFirst = SIZE_MAX;
		for ( size_t I = 0; I < m_rReport.vResults.size(); ++I ) {
			const V::MX_RESULT & rRes = m_rReport.vResults[I];
			if ( rRes.ui32Rule != _ui32Rule ) { continue; }
			if ( sFirst == SIZE_MAX ) { sFirst = I; }
			if ( rRes.ui8Status == V::MX_S_ERROR || rRes.ui8Status == V::MX_S_WARNING ) { return I; }
		}
		return sFirst;
	}

	/**
	 * Gets the results that name a rule as their prerequisite.
	 *
	 * \param _ui32Rule The rule.
	 * \return Returns the results.
	 **/
	std::vector<size_t> CPeValidationPage::Dependents( uint32_t _ui32Rule ) const {
		std::vector<size_t> vRet;
		if ( !_ui32Rule ) { return vRet; }
		for ( size_t I = 0; I < m_rReport.vResults.size(); ++I ) {
			if ( m_rReport.vResults[I].ui32Prereq == _ui32Rule ) { vRet.push_back( I ); }
		}
		return vRet;
	}

	/**
	 * Gets the selected results in display order.
	 *
	 * \return Returns the results.
	 **/
	std::vector<size_t> CPeValidationPage::SelectedResults() const {
		std::vector<size_t> vRet;
		if ( !m_ptResults ) { return vRet; }
		const std::vector<uint32_t> vSel = m_ptResults->SelectedIds();
		const std::set<uint32_t> sSel( vSel.begin(), vSel.end() );
		for ( uint32_t ui32Id : m_ptResults->RowIds() ) {
			if ( sSel.count( ui32Id ) && size_t( ui32Id ) < m_rReport.vResults.size() ) { vRet.push_back( size_t( ui32Id ) ); }
		}
		if ( vRet.empty() && m_sSel < m_rReport.vResults.size() ) { vRet.push_back( m_sSel ); }
		return vRet;
	}

	/**
	 * Gets the results an export includes.
	 *
	 * \param _ui32Include What to include (MX_INCLUDE).
	 * \return Returns the results.
	 **/
	std::vector<size_t> CPeValidationPage::ExportResults( uint32_t _ui32Include ) const {
		std::vector<size_t> vRet;
		switch ( _ui32Include ) {
			case MX_IN_VISIBLE : {
				if ( m_ptResults ) {
					for ( uint32_t ui32Id : m_ptResults->RowIds() ) {
						if ( size_t( ui32Id ) < m_rReport.vResults.size() ) { vRet.push_back( size_t( ui32Id ) ); }
					}
				}
				break;
			}
			case MX_IN_FINDINGS : {
				for ( size_t I = 0; I < m_rReport.vResults.size(); ++I ) {
					const uint8_t ui8S = m_rReport.vResults[I].ui8Status;
					if ( ui8S == V::MX_S_ERROR || ui8S == V::MX_S_WARNING || ui8S == V::MX_S_INFO || ui8S == V::MX_S_NOT_EVALUATED ) { vRet.push_back( I ); }
				}
				break;
			}
			case MX_IN_SELECTED : {
				vRet = SelectedResults();
				break;
			}
			default : {
				for ( size_t I = 0; I < m_rReport.vResults.size(); ++I ) { vRet.push_back( I ); }
			}
		}
		return vRet;
	}

	/**
	 * Shows the Export Report dialog.
	 *
	 * \param _ui32Include The initial Include choice (MX_INCLUDE).
	 **/
	void CPeValidationPage::ShowExport( uint32_t _ui32Include ) {
		if ( !m_bHasReport ) { return; }
		MX_VALIDATION_EXPORT_STATE veExport;
		veExport.ui32Format = V::MX_F_TEXT;
		veExport.bSelection = !SelectedResults().empty();
		veExport.ui32Include = (_ui32Include == MX_IN_SELECTED && !veExport.bSelection) ? uint32_t( MX_IN_ALL ) : _ui32Include;
		veExport.fBuild = [this]( uint32_t _ui32Format, uint32_t _ui32Inc ) { return V::ReportText( m_rReport, ExportResults( _ui32Inc ), _ui32Format ); };
		veExport.fSave = [this]( HWND _hOwner, uint32_t _ui32Format, uint32_t _ui32Inc ) { return SaveReport( _hOwner, _ui32Format, _ui32Inc ); };
		CPeValidationExportDialog::Show( this, veExport );
	}

	/**
	 * Asks for a file and saves a report.
	 *
	 * \param _hOwner The owner of the Save As dialog.
	 * \param _ui32Format The format (CPeValidation::MX_FORMAT).
	 * \param _ui32Include What to include (MX_INCLUDE).
	 * \return Returns true if the report was saved.
	 **/
	bool CPeValidationPage::SaveReport( HWND _hOwner, uint32_t _ui32Format, uint32_t _ui32Include ) {
		const CSecureWString swsFilters[3][2] = { { _DEC_WS_A5D94803_Text_report____txt_, _DEC_WS_EEC89EE2___txt }, { _DEC_WS_EE57A1D5_CSV____csv_, _DEC_WS_FA5B93F0___csv }, { _DEC_WS_A8C628DB_JSON____json_, _DEC_WS_2347ECCF___json } };
		const CSecureWString swsExts[3] = { _DEC_WS_82DF8146__txt, _DEC_WS_964C8C54__csv, _DEC_WS_F2909C21__json };
		const uint32_t ui32Fmt = std::min<uint32_t>( _ui32Format, 2 );
		std::wstring wsFilter = swsFilters[ui32Fmt][0];
		wsFilter.push_back( L'\0' );
		wsFilter += swsFilters[ui32Fmt][1];
		wsFilter.push_back( L'\0' );
		wsFilter.push_back( L'\0' );
		std::wstring wsName = m_ppoPeObject ? m_ppoPeObject->GetPath() : std::wstring();
		const size_t sSlash = wsName.find_last_of( std::wstring( { L'\\', L'/' } ) );
		if ( sSlash != std::wstring::npos ) { wsName = wsName.substr( sSlash + 1 ); }
		wsName += _DEC_WS_57600EF3__Validation;
		wsName = wsName.substr( 0, 200 );
		for ( auto & aChar : wsName ) {
			if ( aChar < 0x20 || aChar == L'\\' || aChar == L'/' || aChar == L':' || aChar == L'*' || aChar == L'?' || aChar == L'"' || aChar == L'<' || aChar == L'>' || aChar == L'|' ) { aChar = L'_'; }
		}
		std::wstring wsFile( 0x8000, L'\0' );
		std::copy( wsName.begin(), wsName.end(), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = _hOwner ? _hOwner : Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return false; }
		std::wstring wsPath = ofnFile.lpstrFile;
		size_t sNameStart = 0;
		for ( size_t I = 0; I < wsPath.size(); ++I ) {
			if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sNameStart = I + 1; }
		}
		if ( wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += swsExts[ui32Fmt]; }
		const std::vector<size_t> vResults = ExportResults( _ui32Include );
		std::vector<uint8_t> vData;
		try {
			vData = Utf8( V::ReportText( m_rReport, vResults, ui32Fmt ), ui32Fmt != V::MX_F_JSON );
		}
		catch ( ... ) { vData.clear(); }
		bool bOk = false;
		if ( vData.size() ) {
			HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
			if ( hFile != INVALID_HANDLE_VALUE ) {
				DWORD dwWritten = 0;
				bOk = vData.size() <= 0xFFFFFFFFULL && ::WriteFile( hFile, vData.data(), DWORD( vData.size() ), &dwWritten, NULL ) && dwWritten == vData.size();
				::CloseHandle( hFile );
				if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
			}
		}
		if ( !bOk ) {
			SetMessage( _DEC_WS_587296D2_The_report_could_not_be_written__ + CSecureWString( wsPath ), true );
			const std::wstring wsTitle = _DEC_WS_DC957DD1_Export_Validation_Report;
			const std::wstring wsError = _DEC_WS_84490903_The_report_could_not_be_written_to_the_chosen_file_;
			lsw::CBase::MessageBoxError( _hOwner ? _hOwner : Wnd(), wsError.c_str(), wsTitle.c_str() );
			return false;
		}
		SetMessage( _DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( vResults.size() ) + (vResults.size() == 1 ? _DEC_WS_CC7977B6__result_to_ : _DEC_WS_97EC923E__results_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false );
		return true;
	}

	/**
	 * Shows the results table's context menu.
	 *
	 * \param _iX The screen X (-1 for the keyboard).
	 * \param _iY The screen Y (-1 for the keyboard).
	 * \return Returns true if the menu was handled.
	 **/
	bool CPeValidationPage::ResultMenu( INT _iX, INT _iY ) {
		if ( !m_ptResults ) { return false; }
		const uint32_t ui32Id = m_ptResults->SelectedId();
		const bool bRow = size_t( ui32Id ) < m_rReport.vResults.size();
		const std::vector<size_t> vSel = SelectedResults();
		const V::MX_RESULT rRes = bRow ? m_rReport.vResults[ui32Id] : V::MX_RESULT();
		uint64_t ui64Target = UINT64_MAX, ui64RvaOff = 0;
		const uint8_t ui8Page = bRow ? RelatedPage( rRes, ui64Target ) : uint8_t( V::MX_PG_NONE );
		const bool bRvaOff = bRow && ReferencedOffset( size_t( ui32Id ), ui64RvaOff );
		const bool bRelated = bRow && (Dependents( rRes.ui32Rule ).size() || rRes.ui32Prereq);
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		fItem( 1, ui8Page != V::MX_PG_NONE ? _DEC_WS_12FF3182__Go_to_ + CSecureWString( V::PageName( ui8Page ) ) : _DEC_WS_3AF0C9BD__Go_to_Related_Page, ui8Page != V::MX_PG_NONE );
		fItem( 2, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bRow && rRes.bOffset );
		fItem( 3, _DEC_WS_8F8C61F4_Go_to_Referenced__Address, bRvaOff );
		fSep();
		fItem( 4, _DEC_WS_6835EE1E_Copy_Rule__ID, bRow );
		fItem( 5, _DEC_WS_E9ABA899_Copy__Finding, bRow );
		fItem( 6, _DEC_WS_12146221_Copy_File__Offset, bRow && rRes.bOffset );
		fItem( 7, _DEC_WS_0E02BBB5_Copy__RVA, bRow && rRes.bRva );
		fItem( 8, _DEC_WS_5A20FE15_Copy_O_bserved_Value, bRow && rRes.wsObserved.size() );
		fItem( 9, _DEC_WS_818CD637_Copy__Expected_Value, bRow && rRes.wsExpected.size() );
		fItem( 10, _DEC_WS_6562B035_Copy__Complete_Details, bRow );
		fItem( 11, _DEC_WS_DABA9D7C_Copy__Selected_Rows, vSel.size() != 0 );
		fSep();
		fItem( 12, _DEC_WS_7D9554C2_E_xport_Selected_Results + Ellipsis(), vSel.size() != 0 );
		fSep();
		fItem( 13, _DEC_WS_9E2A9582_Show_Re_lated_Findings, bRelated );
		fItem( 14, _DEC_WS_5AE7151C_Show__Prerequisite_Finding, bRow && rRes.ui32Prereq && FirstOfRule( rRes.ui32Prereq ) != SIZE_MAX );
		fItem( 15, _DEC_WS_78DBD18C_Filter_by_Ca_tegory, bRow );
		fItem( 16, _DEC_WS_7220A8D5_Filter_by_R_ule, bRow );
		fSep();
		fItem( 17, _DEC_WS_AA400C29_Re_validate, m_ppoPeObject != nullptr && !m_spJob );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( m_ptResults->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		switch ( iCmd ) {
			case 1 : { GoToPage( size_t( ui32Id ) ); break; }
			case 2 : { OpenInHex( size_t( ui32Id ) ); break; }
			case 3 : {
				if ( bRvaOff && m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, ui64RvaOff, 1 ); }
				break;
			}
			case 4 : { Copy( CSecureWString( V::RuleId( rRes.ui32Rule ) ), _DEC_WS_85092856_rule_ID ); break; }
			case 5 : { Copy( CSecureWString( rRes.wsFinding ), _DEC_WS_A7191336_finding ); break; }
			case 6 : { Copy( Hex8( rRes.ui64Offset ), _DEC_WS_FB3D4CAD_file_offset ); break; }
			case 7 : { Copy( Hex8( rRes.ui32Rva ), _DEC_WS_7D43A818_RVA ); break; }
			case 8 : { Copy( CSecureWString( rRes.wsObserved ), _DEC_WS_5D04C7BF_observed_value ); break; }
			case 9 : { Copy( CSecureWString( rRes.wsExpected ), _DEC_WS_906FCD78_expected_value ); break; }
			case 10 : { Copy( CSecureWString( V::ReportText( m_rReport, { size_t( ui32Id ) }, V::MX_F_TEXT ) ), _DEC_WS_72260B8A_details ); break; }
			case 11 : { Copy( m_ptResults->SelectedText(), _DEC_WS_38AA8EA7_selected_rows ); break; }
			case 12 : { ShowExport( MX_IN_SELECTED ); break; }
			case 13 : {
				m_ui32RuleFilter = 0;
				m_ui32Category = V::MX_C_TOTAL;
				m_ui32Show = MX_SH_ALL;
				m_wsFind = Lower( V::RuleId( rRes.ui32Prereq && !Dependents( rRes.ui32Rule ).size() ? rRes.ui32Prereq : rRes.ui32Rule ) );
				SyncFilters();
				FillResults();
				SelectResult( size_t( ui32Id ), true );
				break;
			}
			case 14 : { SelectResult( FirstOfRule( rRes.ui32Prereq ), true ); break; }
			case 15 : {
				m_ui32Category = V::RuleCategory( rRes.ui32Rule );
				SyncFilters();
				FillResults();
				SelectResult( size_t( ui32Id ), true );
				break;
			}
			case 16 : {
				m_ui32RuleFilter = rRes.ui32Rule;
				m_ui32Show = MX_SH_ALL;
				SyncFilters();
				FillResults();
				SelectResult( size_t( ui32Id ), true );
				break;
			}
			case 17 : { RunValidation(); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Copies text to the clipboard and reports it.
	 *
	 * \param _swsText The text.
	 * \param _swsWhat What was copied.
	 **/
	void CPeValidationPage::Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
		if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Sets the message shown under the results.
	 *
	 * \param _swsText The message.
	 * \param _bError True for an error.
	 **/
	void CPeValidationPage::SetMessage( const CSecureWString &_swsText, bool _bError ) {
		m_swsMessage = _swsText;
		m_bMessageError = _bError;
		Layout();
	}

	/**
	 * Reads the size and last-write time of the file.
	 *
	 * \param _ui64Size Receives the size.
	 * \param _ui64Time Receives the last-write time.
	 * \return Returns true if the attributes were read.
	 **/
	bool CPeValidationPage::FileStamp( uint64_t &_ui64Size, uint64_t &_ui64Time ) const {
		if ( !m_ppoPeObject || m_ppoPeObject->GetPath().empty() ) { return false; }
		WIN32_FILE_ATTRIBUTE_DATA fadData = {};
		if ( !::GetFileAttributesExW( m_ppoPeObject->GetPath().c_str(), GetFileExInfoStandard, &fadData ) ) { return false; }
		_ui64Size = (uint64_t( fadData.nFileSizeHigh ) << 32) | fadData.nFileSizeLow;
		_ui64Time = (uint64_t( fadData.ftLastWriteTime.dwHighDateTime ) << 32) | fadData.ftLastWriteTime.dwLowDateTime;
		return true;
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeValidationPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Measures and optionally draws the summary under the title.
	 *
	 * \param _hDc The device context.
	 * \param _bDraw True to draw.
	 * \return Returns the bottom of the summary in content coordinates.
	 **/
	int CPeValidationPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		struct MX_PART {
			CSecureWString												swsLabel;
			CSecureWString												swsValue;
			COLORREF													crColor;
		};
		std::vector<MX_PART> vParts;
		CSecureWString swsState;
		COLORREF crState = cColors.crText;
		if ( m_spJob ) { swsState = _DEC_WS_E09CB0F3_Running; }
		else if ( !m_bHasReport ) {
			swsState = _DEC_WS_73ADF836_Not_run;
			crState = cColors.crSubtle;
		}
		else if ( m_bOutdated ) {
			swsState = _DEC_WS_55F904B7_Outdated;
			crState = cColors.crWarning;
		}
		else if ( !m_rReport.bComplete ) {
			swsState = _DEC_WS_32C11160_Incomplete;
			crState = cColors.crWarning;
		}
		else if ( m_rReport.sCounts[V::MX_S_ERROR] ) {
			swsState = _DEC_WS_A6C8836B_Errors_found;
			crState = cColors.crBad;
		}
		else if ( m_rReport.sCounts[V::MX_S_WARNING] ) {
			swsState = _DEC_WS_A53686D1_Warnings_found;
			crState = cColors.crWarning;
		}
		else {
			swsState = _DEC_WS_521B6862_No_problems_found;
			crState = cColors.crGood;
		}
		vParts.push_back( { _DEC_WS_CFC95389_Status_, swsState, crState } );
		vParts.push_back( { _DEC_WS_7D461E52_Profile_, CSecureWString( V::ProfileName( m_bHasReport ? m_rReport.ui8Profile : m_ui8Profile ) ), cColors.crText } );
		if ( m_bHasReport ) {
			vParts.push_back( { _DEC_WS_3C44D517_Rules_, CPeFormat::Dec( m_rReport.vRules.size() ), cColors.crText } );
			vParts.push_back( { _DEC_WS_F73D23F0_Results_, CPeFormat::Dec( m_rReport.vResults.size() ), cColors.crText } );
		}
		if ( m_ppoPeObject ) { vParts.push_back( { _DEC_WS_A63472AE_File_size_, CPeFormat::Dec( m_ppoPeObject->FileSize() ) + _DEC_WS_C1D51046__bytes, cColors.crText } ); }
		int iX = iMargin;
		for ( auto & aPart : vParts ) {
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, aPart.swsValue.c_str(), MX_F_BOLD );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iSmallH ), MX_F_BOLD, aPart.crColor, uiLine );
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
	int CPeValidationPage::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = ControlText( _pwButton );
		int iW = Scale( 72 );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			iW = std::max( iW, TextWidth( hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 24 ) );
			::ReleaseDC( Wnd(), hDc );
		}
		return iW;
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeValidationPage::ControlText( const CWidget * _pwControl ) {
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
	 * Gets the color of a status.
	 *
	 * \param _ui8Status The status (CPeValidation::MX_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeValidationPage::StatusColor( uint8_t _ui8Status ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui8Status ) {
			case V::MX_S_ERROR : { return cColors.crBad; }
			case V::MX_S_WARNING : { return cColors.crWarning; }
			case V::MX_S_INFO : { return cColors.crAccent; }
			case V::MX_S_PASSED : { return cColors.crGood; }
			case V::MX_S_NOT_EVALUATED : { return RGB( 0x8A, 0x63, 0xD2 ); }
			default : { return cColors.crSubtle; }
		}
	}

	/**
	 * Gets the glyph of a status.
	 *
	 * \param _ui8Status The status (CPeValidation::MX_STATUS).
	 * \return Returns the Segoe MDL2 Assets glyph.
	 **/
	wchar_t CPeValidationPage::StatusGlyph( uint8_t _ui8Status ) {
		switch ( _ui8Status ) {
			case V::MX_S_ERROR : { return wchar_t( 0xEA39 ); }
			case V::MX_S_WARNING : { return wchar_t( 0xE7BA ); }
			case V::MX_S_INFO : { return wchar_t( 0xE946 ); }
			case V::MX_S_PASSED : { return wchar_t( 0xE73E ); }
			case V::MX_S_NOT_EVALUATED : { return wchar_t( 0xE9CE ); }
			default : { return wchar_t( 0xE738 ); }
		}
	}

	/**
	 * Draws the control.
	 **/
	void CPeValidationPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_59F158BE_Validation;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = _DEC_WS_BDD7C34D_Static_checks + CPeFormat::Dot() + _DEC_WS_52C2E3F2_the_file_is_never_executed;
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		SummaryBottom( _hDc, true );
		auto fCard = [&]( const LSW_RECT &_rCard ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rToolCard );
		fCard( m_rFilterCard );
		fCard( m_rListCard );
		fCard( m_rDetailCard );
		if ( m_rProgress.right > m_rProgress.left && m_spJob ) {
			LSW_RECT rTrack( m_rProgress.left, fY( m_rProgress.top ), m_rProgress.right, fY( m_rProgress.bottom ) );
			FillRoundRect( _hDc, rTrack, Scale( 3 ), cColors.crCard, cColors.crBorder, false );
			const uint32_t ui32Prog = std::min<uint32_t>( m_spJob->aui32Progress.load(), 1000 );
			const int iFill = int( int64_t( rTrack.Width() ) * ui32Prog / 1000 );
			if ( iFill > 0 ) {
				LSW_RECT rFill( rTrack.left, rTrack.top, rTrack.left + iFill, rTrack.bottom );
				FillRoundRect( _hDc, rFill, Scale( 3 ), cColors.crAccent, cColors.crAccent, false );
			}
		}
		for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
			const MX_TILE & tTile = m_vTiles[I];
			LSW_RECT rTile( tTile.rRect.left, fY( tTile.rRect.top ), tTile.rRect.right, fY( tTile.rRect.bottom ) );
			if ( rTile.bottom < _rClient.top || rTile.top > _rClient.bottom ) { continue; }
			const COLORREF crStatus = StatusColor( tTile.ui8Status );
			bool bActive = false;
			switch ( tTile.ui8Status ) {
				case V::MX_S_ERROR : { bActive = m_ui32Show == MX_SH_ERRORS; break; }
				case V::MX_S_WARNING : { bActive = m_ui32Show == MX_SH_WARNINGS; break; }
				case V::MX_S_INFO : { bActive = m_ui32Show == MX_SH_INFO; break; }
				case V::MX_S_PASSED : { bActive = m_ui32Show == MX_SH_PASSED; break; }
				case V::MX_S_NOT_EVALUATED : { bActive = m_ui32Show == MX_SH_NOT_EVALUATED; break; }
				default : { bActive = m_ui32Show == MX_SH_NOT_APPLICABLE; }
			}
			const COLORREF crFill = bActive ? Blend( crStatus, cColors.crBack, 0.85 ) : (I == m_sHoverTile ? cColors.crHover : cColors.crBack);
			FillRoundRect( _hDc, rTile, Scale( 6 ), crFill, bActive ? crStatus : cColors.crBorder, true );
			LSW_RECT rBar( rTile.left + Scale( 1 ), rTile.top + Scale( 6 ), rTile.left + Scale( 4 ), rTile.bottom - Scale( 6 ) );
			::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( crStatus ) );
			const size_t sCount = m_bHasReport ? m_rReport.sCounts[tTile.ui8Status] : 0;
			const CSecureWString swsCount = m_bHasReport ? CPeFormat::Dec( sCount ) : CPeFormat::Dash();
			LSW_RECT rNum( rTile.left + Scale( 12 ), rTile.top + Scale( 6 ), rTile.right - Scale( 8 ), rTile.top + Scale( 6 ) + FontHeight( MX_F_TITLE ) );
			Text( _hDc, swsCount.c_str(), rNum, MX_F_TITLE, sCount ? crStatus : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			LSW_RECT rName( rTile.left + Scale( 12 ), rNum.bottom + Scale( 2 ), rTile.right - Scale( 8 ), rTile.bottom - Scale( 4 ) );
			const CSecureWString swsName = CSecureWString( V::StatusName( tTile.ui8Status ) );
			Text( _hDc, swsName.c_str(), rName, MX_F_SMALL, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		for ( size_t I = 0; I < m_vLinks.size(); ++I ) {
			const MX_LINK & lLink = m_vLinks[I];
			LSW_RECT rCard( lLink.rRect.left, fY( lLink.rRect.top ), lLink.rRect.right, fY( lLink.rRect.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { continue; }
			const COLORREF crStatus = StatusColor( lLink.ui8Status );
			FillRoundRect( _hDc, rCard, Scale( 5 ), I == m_sHoverLink ? cColors.crHover : cColors.crCard, I == m_sHoverLink ? cColors.crAccent : cColors.crBorder, true );
			LSW_RECT rBar( rCard.left + Scale( 1 ), rCard.top + Scale( 5 ), rCard.left + Scale( 4 ), rCard.bottom - Scale( 5 ) );
			::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( crStatus ) );
			const int iTextL = rCard.left + Scale( 12 );
			LSW_RECT rLine1( iTextL, rCard.top + Scale( 6 ), rCard.right - Scale( 8 ), rCard.top + Scale( 6 ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, lLink.swsTitle.c_str(), rLine1, MX_F_BOLD, lLink.sResult < m_rReport.vResults.size() ? cColors.crText : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
			LSW_RECT rLine2( iTextL, rLine1.bottom + Scale( 2 ), rCard.right - Scale( 8 ), rCard.bottom - Scale( 4 ) );
			Text( _hDc, lLink.swsText.c_str(), rLine2, MX_F_SMALL, crStatus, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		for ( auto & aLabel : m_vLabels ) {
			const LSW_RECT rLabel( aLabel.iX, fY( aLabel.iY ), aLabel.iX + aLabel.iW, fY( aLabel.iY ) + aLabel.iH );
			if ( rLabel.bottom < _rClient.top || rLabel.top > _rClient.bottom ) { continue; }
			const COLORREF crText = aLabel.crColor == CLR_INVALID ? cColors.crSubtle : aLabel.crColor;
			Text( _hDc, aLabel.swsText.c_str(), rLabel, aLabel.fFont, crText, aLabel.uiFormat ? aLabel.uiFormat : (DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX) );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeValidationPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeValidationPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			switch ( _wId ) {
				case MX_CI_RUN : {
					if ( m_spJob ) {
						m_spJob->abCancel = true;
						m_bRestart = false;
					}
					else { RunValidation(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_PROFILE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui8Profile = uint8_t( fSel( m_pwProfile, V::MX_P_STRICT, V::MX_P_RECOMMENDED ) );
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPORT : {
					ShowExport( MX_IN_ALL );
					return LSW_H_HANDLED;
				}
				case MX_CI_SHOW : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Show = fSel( m_pwShow, MX_SH_NOT_APPLICABLE, MX_SH_FINDINGS );
						FillResults();
						UpdateButtons();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CATEGORY : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const uint32_t ui32Sel = fSel( m_pwCategory, V::MX_C_TOTAL, 0 );
						m_ui32Category = ui32Sel == 0 ? uint32_t( V::MX_C_TOTAL ) : ui32Sel - 1;
						FillResults();
						UpdateButtons();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FIND : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsFind = Lower( Trimmed( ControlText( m_pwFind ) ) );
						FillResults();
						UpdateButtons();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CLEAR : {
					ClearFilters();
					return LSW_H_HANDLED;
				}
				case MX_CI_PREV : {
					Step( -1 );
					return LSW_H_HANDLED;
				}
				case MX_CI_NEXT : {
					Step( 1 );
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO : {
					GoToPage( m_sSel );
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_HEX : {
					OpenInHex( m_sSel );
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY : {
					if ( m_sSel < m_rReport.vResults.size() ) { Copy( CSecureWString( V::ReportText( m_rReport, { m_sSel }, V::MX_F_TEXT ) ), _DEC_WS_72260B8A_details ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPORT_DETAILS : {
					ShowExport( MX_IN_SELECTED );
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
	CWidget::LSW_HANDLED CPeValidationPage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		try {
			if ( _uiptrId == MX_JOB_TIMER ) {
				FinishJob();
				UpdateButtons();
				return LSW_H_HANDLED;
			}
			if ( _uiptrId == MX_WATCH_TIMER ) {
				if ( m_bHasReport && m_bWatch && !m_bOutdated && !m_spJob && ::IsWindowVisible( Wnd() ) ) {
					uint64_t ui64Size = 0, ui64Time = 0;
					if ( !FileStamp( ui64Size, ui64Time ) || ui64Size != m_ui64WatchSize || ui64Time != m_ui64WatchTime ) {
						m_bOutdated = true;
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
				}
				return LSW_H_HANDLED;
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeValidationPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		try {
			const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
			for ( size_t I = 0; I < m_vLinks.size(); ++I ) {
				const LSW_RECT & rR = m_vLinks[I].rRect;
				if ( iX >= rR.left && iX < rR.right && iY >= rR.top && iY < rR.bottom ) {
					if ( m_vLinks[I].sResult < m_rReport.vResults.size() ) { SelectResult( m_vLinks[I].sResult, true ); }
					return LSW_H_HANDLED;
				}
			}
			for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
				const LSW_RECT & rR = m_vTiles[I].rRect;
				if ( iX >= rR.left && iX < rR.right && iY >= rR.top && iY < rR.bottom ) {
					uint32_t ui32Show = MX_SH_ALL;
					switch ( m_vTiles[I].ui8Status ) {
						case V::MX_S_ERROR : { ui32Show = MX_SH_ERRORS; break; }
						case V::MX_S_WARNING : { ui32Show = MX_SH_WARNINGS; break; }
						case V::MX_S_INFO : { ui32Show = MX_SH_INFO; break; }
						case V::MX_S_PASSED : { ui32Show = MX_SH_PASSED; break; }
						case V::MX_S_NOT_EVALUATED : { ui32Show = MX_SH_NOT_EVALUATED; break; }
						default : { ui32Show = MX_SH_NOT_APPLICABLE; }
					}
					m_ui32Show = m_ui32Show == ui32Show ? uint32_t( MX_SH_FINDINGS ) : ui32Show;
					SyncFilters();
					FillResults();
					UpdateButtons();
					Layout();
					return LSW_H_HANDLED;
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeValidationPage::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
		size_t sLink = SIZE_MAX, sTile = SIZE_MAX;
		for ( size_t I = 0; I < m_vLinks.size(); ++I ) {
			const LSW_RECT & rR = m_vLinks[I].rRect;
			if ( iX >= rR.left && iX < rR.right && iY >= rR.top && iY < rR.bottom && m_vLinks[I].sResult < m_rReport.vResults.size() ) { sLink = I; }
		}
		for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
			const LSW_RECT & rR = m_vTiles[I].rRect;
			if ( iX >= rR.left && iX < rR.right && iY >= rR.top && iY < rR.bottom ) { sTile = I; }
		}
		if ( sLink != SIZE_MAX || sTile != SIZE_MAX ) { ::SetCursor( ::LoadCursorW( NULL, IDC_HAND ) ); }
		if ( sLink != m_sHoverLink || sTile != m_sHoverTile ) {
			m_sHoverLink = sLink;
			m_sHoverTile = sTile;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeValidationPage::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHoverLink != SIZE_MAX || m_sHoverTile != SIZE_MAX ) {
			m_sHoverLink = SIZE_MAX;
			m_sHoverTile = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeValidationPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const int iPage = std::max( int( ClientRect().Height() ) - Scale( 40 ), Scale( 40 ) );
		switch ( _uiKeyCode ) {
			case VK_UP : { SetScrollY( m_iScrollY - Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_DOWN : { SetScrollY( m_iScrollY + Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_PRIOR : { SetScrollY( m_iScrollY - iPage ); return LSW_H_HANDLED; }
			case VK_NEXT : { SetScrollY( m_iScrollY + iPage ); return LSW_H_HANDLED; }
			case VK_HOME : { SetScrollY( 0 ); return LSW_H_HANDLED; }
			case VK_END : { SetScrollY( m_iContentH ); return LSW_H_HANDLED; }
			case VK_F5 : { if ( !m_spJob ) { RunValidation(); } return LSW_H_HANDLED; }
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
