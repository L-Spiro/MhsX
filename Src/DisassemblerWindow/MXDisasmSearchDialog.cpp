#include "MXDisasmSearchDialog.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <commctrl.h>


namespace mx {

	CDisasmSearchDialog::CDisasmSearchDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pdData( reinterpret_cast<MX_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _qQuery The search to show; changed only if the user clicks Find.
	 * \param _vHistory Recent searches, the most recent first.
	 * \param _bManySpaces True if there is more than one address space.
	 * \return Returns true if the user clicked Find.
	 **/
	bool CDisasmSearchDialog::Show( CWidget * _pwParent, CDisasmSearch::MX_QUERY &_qQuery, const std::vector<std::wstring> &_vHistory, bool _bManySpaces ) {
		try {
			CDisasmSearch::MX_QUERY qCopy = _qQuery;
			MX_DATA dData;
			dData.pqQuery = &qCopy;
			dData.pvHistory = &_vHistory;
			dData.bManySpaces = _bManySpaces;
			if ( !CDisasmSearchLayout::CreateSearchDialog( _pwParent, reinterpret_cast<uint64_t>(&dData) ) ) { return false; }
			_qQuery = std::move( qCopy );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmSearchDialog::InitDialog() {
		try {
			CWidget * pwText = FindChild( CDisasmSearchLayout::MX_SI_TEXT );
			CWidget * pwKind = FindChild( CDisasmSearchLayout::MX_SI_KIND );
			if ( pwKind && pwKind->Wnd() ) {
				const CSecureWString swsKinds[CDisasmSearch::MX_SK_TOTAL] = {
					CSecureWString( _DEC_WS_0C1223D9_Byte_pattern ),
					CSecureWString( _DEC_WS_9EEC6AF9_Text__ASCII_or_UTF_8_ ),
					CSecureWString( _DEC_WS_E889BD2C_Text__UTF_16_ ),
					CSecureWString( _DEC_WS_307B9D4D_Text__ASCII__UTF_8__or_UTF_16_ ),
					CSecureWString( _DEC_WS_DB7C6CFE_Text_of_the_listing__instructions__labels__and_comments_ ),
				};
				for ( const auto & swsKind : swsKinds ) { ::SendMessageW( pwKind->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsKind.c_str()) ); }
				const uint8_t ui8Kind = m_pdData && m_pdData->pqQuery ? m_pdData->pqQuery->ui8Kind : uint8_t( CDisasmSearch::MX_SK_BYTES );
				::SendMessageW( pwKind->Wnd(), CB_SETCURSEL, WPARAM( ui8Kind < CDisasmSearch::MX_SK_TOTAL ? ui8Kind : 0 ), 0 );
			}
			if ( pwText && pwText->Wnd() ) {
				if ( m_pdData && m_pdData->pvHistory ) {
					for ( const auto & wsOld : (*m_pdData->pvHistory) ) { ::SendMessageW( pwText->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wsOld.c_str()) ); }
				}
				if ( m_pdData && m_pdData->pqQuery ) { pwText->SetTextW( m_pdData->pqQuery->wsText.c_str() ); }
				::SendMessageW( pwText->Wnd(), CB_SETEDITSEL, 0, MAKELPARAM( 0, -1 ) );
				::SetFocus( pwText->Wnd() );
			}
			auto fCheck = [&]( WORD _wId, bool _bCheck ) {
				CWidget * pwCheck = FindChild( _wId );
				if ( pwCheck && pwCheck->Wnd() ) { ::SendMessageW( pwCheck->Wnd(), BM_SETCHECK, _bCheck ? BST_CHECKED : BST_UNCHECKED, 0 ); }
			};
			if ( m_pdData && m_pdData->pqQuery ) {
				fCheck( CDisasmSearchLayout::MX_SI_CASE, m_pdData->pqQuery->bCase );
				fCheck( CDisasmSearchLayout::MX_SI_BACKWARD, m_pdData->pqQuery->bBackward );
				fCheck( CDisasmSearchLayout::MX_SI_ALL, m_pdData->pqQuery->bFindAll );
				fCheck( CDisasmSearchLayout::MX_SI_SPACES, m_pdData->pqQuery->bAllSpaces );
			}
			UpdateControls();
		}
		catch ( ... ) {}
		CParent::InitDialog();
		CWidget * pwText = FindChild( CDisasmSearchLayout::MX_SI_TEXT );
		if ( pwText && pwText->Wnd() ) { ::SetFocus( pwText->Wnd() ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmSearchDialog::Close() {
		::EndDialog( Wnd(), FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND.
	 *
	 * \param _wCtrlCode The notification code.
	 * \param _wId The command.
	 * \param _pwSrc The control.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmSearchDialog::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CDisasmSearchLayout::MX_SI_OK : {
				Accept();
				break;
			}
			case CDisasmSearchLayout::MX_SI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
				break;
			}
			case CDisasmSearchLayout::MX_SI_KIND : {
				if ( _wCtrlCode == CBN_SELCHANGE ) { UpdateControls(); }
				break;
			}
			case CDisasmSearchLayout::MX_SI_ALL : {
				if ( _wCtrlCode == BN_CLICKED ) { UpdateControls(); }
				break;
			}
			case CDisasmSearchLayout::MX_SI_TEXT : {
				if ( _wCtrlCode == CBN_EDITCHANGE || _wCtrlCode == CBN_SELCHANGE ) {
					CWidget * pwError = FindChild( CDisasmSearchLayout::MX_SI_ERROR );
					if ( pwError ) { pwError->SetTextW( CSecureWString().c_str() ); }
				}
				break;
			}
			default : { break; }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles IDOK and IDCANCEL.
	 *
	 * \param _wId The command.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmSearchDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDOK : {
				Accept();
				return LSW_H_HANDLED;
			}
			case IDCANCEL : { return Close(); }
			default : { break; }
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Reads the search from the controls.
	 *
	 * \param _qQuery Receives the search.
	 **/
	void CDisasmSearchDialog::ReadQuery( CDisasmSearch::MX_QUERY &_qQuery ) {
		try {
			CWidget * pwText = FindChild( CDisasmSearchLayout::MX_SI_TEXT );
			_qQuery.wsText = pwText ? pwText->GetTextW() : std::wstring();
			CWidget * pwKind = FindChild( CDisasmSearchLayout::MX_SI_KIND );
			const LRESULT lrSel = (pwKind && pwKind->Wnd()) ? ::SendMessageW( pwKind->Wnd(), CB_GETCURSEL, 0, 0 ) : CB_ERR;
			_qQuery.ui8Kind = (lrSel >= 0 && lrSel < CDisasmSearch::MX_SK_TOTAL) ? uint8_t( lrSel ) : uint8_t( CDisasmSearch::MX_SK_BYTES );
			auto fChecked = [&]( WORD _wId ) {
				CWidget * pwCheck = FindChild( _wId );
				return pwCheck && pwCheck->Wnd() && ::SendMessageW( pwCheck->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
			};
			_qQuery.bCase = fChecked( CDisasmSearchLayout::MX_SI_CASE );
			_qQuery.bBackward = fChecked( CDisasmSearchLayout::MX_SI_BACKWARD );
			_qQuery.bFindAll = fChecked( CDisasmSearchLayout::MX_SI_ALL );
			_qQuery.bAllSpaces = fChecked( CDisasmSearchLayout::MX_SI_SPACES ) && _qQuery.bFindAll && _qQuery.ui8Kind != CDisasmSearch::MX_SK_LISTING &&
				m_pdData && m_pdData->bManySpaces;
		}
		catch ( ... ) {}
	}

	/**
	 * Shows how to write what to find, and enables the options that apply.
	 **/
	void CDisasmSearchDialog::UpdateControls() {
		try {
			CDisasmSearch::MX_QUERY qQuery;
			ReadQuery( qQuery );
			CSecureWString swsHelp;
			switch ( qQuery.ui8Kind ) {
				case CDisasmSearch::MX_SK_BYTES : { swsHelp = _DEC_WS_A3B2796F_Hexadecimal_bytes__such_as_48_8B_05_or_488B05_______or____matches_any_byte__and_4__or__F_matches_any_digit___Quoted_text_is_UTF_8___abc___or_UTF_16__L_abc___; break; }
				case CDisasmSearch::MX_SK_LISTING : { swsHelp = _DEC_WS_1CBFA852_Finds_lines_whose_address__instruction__operands__label__or_comment_contain_the_text___A_large_listing_is_searched_a_part_at_a_time__press_Esc_to_stop_; break; }
				default : { swsHelp = _DEC_WS_5F2C67ED_Finds_the_text_in_the_bytes_of_the_space__ignoring_the_case_of_letters_unless_Match_Case_is_checked_; }
			}
			CWidget * pwHelp = FindChild( CDisasmSearchLayout::MX_SI_HELP );
			if ( pwHelp ) { pwHelp->SetTextW( swsHelp.c_str() ); }
			auto fEnable = [&]( WORD _wId, bool _bEnable ) {
				CWidget * pwControl = FindChild( _wId );
				if ( pwControl && pwControl->Wnd() ) { ::EnableWindow( pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
			};
			fEnable( CDisasmSearchLayout::MX_SI_CASE, qQuery.ui8Kind != CDisasmSearch::MX_SK_BYTES );
			fEnable( CDisasmSearchLayout::MX_SI_BACKWARD, !qQuery.bFindAll );
			fEnable( CDisasmSearchLayout::MX_SI_SPACES, qQuery.bFindAll && qQuery.ui8Kind != CDisasmSearch::MX_SK_LISTING && m_pdData && m_pdData->bManySpaces );
		}
		catch ( ... ) {}
	}

	/**
	 * Checks the search and closes the dialog, or shows what is wrong.
	 **/
	void CDisasmSearchDialog::Accept() {
		if ( !m_pdData || !m_pdData->pqQuery ) {
			::EndDialog( Wnd(), FALSE );
			return;
		}
		try {
			CDisasmSearch::MX_QUERY qQuery;
			ReadQuery( qQuery );
			std::wstring wsError;
			if ( qQuery.ui8Kind == CDisasmSearch::MX_SK_LISTING ) {
				if ( qQuery.wsText.empty() ) { wsError = CSecureWString( _DEC_WS_4D71F78E_Type_the_text_to_find_ ); }
			}
			else {
				std::vector<CDisasmSearch::MX_PATTERN> vPatterns;
				CDisasmSearch::Compile( qQuery, vPatterns, wsError );
				if ( vPatterns.empty() && wsError.empty() ) { wsError = CSecureWString( _DEC_WS_C84B5768_Nothing_to_find_ ); }
			}
			if ( wsError.empty() ) {
				(*m_pdData->pqQuery) = std::move( qQuery );
				::EndDialog( Wnd(), TRUE );
				return;
			}
			CWidget * pwError = FindChild( CDisasmSearchLayout::MX_SI_ERROR );
			if ( pwError ) { pwError->SetTextW( wsError.c_str() ); }
			::MessageBeep( MB_ICONWARNING );
			CWidget * pwText = FindChild( CDisasmSearchLayout::MX_SI_TEXT );
			if ( pwText && pwText->Wnd() ) { ::SetFocus( pwText->Wnd() ); }
		}
		catch ( ... ) { ::EndDialog( Wnd(), FALSE ); }
	}

}	// namespace mx
