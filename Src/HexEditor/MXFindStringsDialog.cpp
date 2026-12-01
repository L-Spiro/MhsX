#include "MXFindStringsDialog.h"
#include "../Strings/MXStringMacros.h"
#include "../Utilities/MXUtilities.h"

#include <ComboBox/LSWComboBox.h>

#include <CommCtrl.h>


namespace mx {

	CFindStringsDialog::CFindStringsDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pfspParms( reinterpret_cast<CFindStringsLayout::MX_FIND_STRINGS_PARMS *>(_ui64Data) ) {
	}
	CFindStringsDialog::~CFindStringsDialog() {
	}

	// == Functions.
	/**
	 * Handles WM_INITDIALOG.  Fills in the settings.
	 *
	 * \return Returns LSW_H_HANDLED (the focus is set here).
	 **/
	CWidget::LSW_HANDLED CFindStringsDialog::InitDialog() {
		CParent::InitDialog();
		RECT rNull, rFind;
		if ( ControlRect( CFindStringsLayout::MX_FSI_REQUIRE_NULL, rNull ) && ControlRect( CFindStringsLayout::MX_FSI_FIND, rFind ) ) {
			m_iAdvancedHeight = std::max<INT>( rFind.top - rNull.top, 0 );
		}
		if ( m_pfspParms && m_pfspParms->ppParms ) {
			try {
				const CFindStrings::MX_PARMS & pParms = (*m_pfspParms->ppParms);
				auto pwMin = FindChild( CFindStringsLayout::MX_FSI_MIN_EDIT );
				if ( pwMin ) {
					::SendMessageW( pwMin->Wnd(), EM_LIMITTEXT, 5, 0 );
					pwMin->SetTextW( std::to_wstring( pParms.ui32MinLen ).c_str() );
				}
				auto pwSpin = FindChild( CFindStringsLayout::MX_FSI_MIN_UPDOWN );
				if ( pwSpin ) {
					::SendMessageW( pwSpin->Wnd(), UDM_SETRANGE32, 1, 65535 );
					::SendMessageW( pwSpin->Wnd(), UDM_SETPOS32, 0, static_cast<LPARAM>(pParms.ui32MinLen) );
				}
				auto pcbType = static_cast<lsw::CComboBox *>(FindChild( CFindStringsLayout::MX_FSI_TYPE_COMBO ));
				if ( pcbType ) {
					for ( uint32_t I = 0; I < CFindStrings::MX_ST_TOTAL; ++I ) {
						const INT iIdx = pcbType->AddString( CFindStrings::TypeName( CFindStrings::MX_STRING_TYPE( I ) ).c_str() );
						if ( iIdx >= 0 ) { pcbType->SetItemData( iIdx, static_cast<LPARAM>(I) ); }
					}
					pcbType->SetCurSelByItemData( static_cast<LPARAM>(pParms.stType) );
				}
				const bool bSel = pParms.bSelection && m_pfspParms->bHasSelection;
				SetChecked( CFindStringsLayout::MX_FSI_ENTIRE, !bSel );
				SetChecked( CFindStringsLayout::MX_FSI_SELECTION, bSel );
				SetChecked( CFindStringsLayout::MX_FSI_REQUIRE_NULL, pParms.bRequireNull );
				SetChecked( CFindStringsLayout::MX_FSI_LETTERS, pParms.bLetters );
				SetChecked( CFindStringsLayout::MX_FSI_NUMBERS, pParms.bNumbers );
				SetChecked( CFindStringsLayout::MX_FSI_UNDERSCORES, pParms.bUnderscores );
				SetChecked( CFindStringsLayout::MX_FSI_SYMBOLS, pParms.bSymbols );
				SetChecked( CFindStringsLayout::MX_FSI_INTL_LETTERS, pParms.bIntlLetters );
				SetChecked( CFindStringsLayout::MX_FSI_INTL_NUMBERS, pParms.bIntlNumbers );
				SetChecked( CFindStringsLayout::MX_FSI_SPACES, pParms.bSpaces );
				SetChecked( CFindStringsLayout::MX_FSI_LINEFEEDS, pParms.bLinefeeds );
				SetChecked( CFindStringsLayout::MX_FSI_CUSTOM, pParms.bCustom );
				auto pwCustom = FindChild( CFindStringsLayout::MX_FSI_CUSTOM_EDIT );
				if ( pwCustom ) { pwCustom->SetTextW( pParms.swsCustom.c_str() ); }
				if ( !pParms.bShowAdvanced ) { ShowAdvanced( false ); }
			}
			catch ( ... ) {}
		}
		UpdateControls();
		auto pwMin = FindChild( CFindStringsLayout::MX_FSI_MIN_EDIT );
		if ( pwMin ) {
			pwMin->SetFocus();
			::SendMessageW( pwMin->Wnd(), EM_SETSEL, 0, -1 );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.  Closes the dialog as Cancel.
	 *
	 * \return Returns LSW_H_HANDLED.
	 **/
	CWidget::LSW_HANDLED CFindStringsDialog::Close() {
		::EndDialog( Wnd(), FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND.
	 *
	 * \param _wCtrlCode 0 = from menu, 1 = from accelerator; otherwise a control notification code.
	 * \param _wId The identifier for the command or control.
	 * \param _pwSrc The source control for control notifications; otherwise nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CFindStringsDialog::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CFindStringsLayout::MX_FSI_ADVANCED_TOGGLE : {
				ShowAdvanced( !m_bAdvancedShown );
				break;
			}
			case CFindStringsLayout::MX_FSI_CUSTOM : {
				UpdateControls();
				break;
			}
			case IDOK : {}												MX_FALLTHROUGH
			case CFindStringsLayout::MX_FSI_FIND : {
				CSecureWString swsError;
				if ( !Gather( swsError ) ) {
					lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), GetTextW().c_str() );
					break;
				}
				::EndDialog( Wnd(), TRUE );
				break;
			}
			case IDCANCEL : {}											MX_FALLTHROUGH
			case CFindStringsLayout::MX_FSI_CANCEL : {
				return Close();
			}
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND from a menu (Enter and Escape).
	 *
	 * \param _wId The menu command identifier.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CFindStringsDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDOK : {
				return Command( BN_CLICKED, CFindStringsLayout::MX_FSI_FIND, nullptr );
			}
			case IDCANCEL : {}											MX_FALLTHROUGH
			case CFindStringsLayout::MX_FSI_CANCEL : {
				return Close();
			}
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Copies the settings from the controls to the parameters and checks them.
	 *
	 * \param _swsError Receives a description of the problem on failure.
	 * \return Returns true if the settings are valid.
	 **/
	bool CFindStringsDialog::Gather( CSecureWString &_swsError ) {
		if ( !m_pfspParms || !m_pfspParms->ppParms ) { return false; }
		try {
			CFindStrings::MX_PARMS pParms = (*m_pfspParms->ppParms);
			auto pwMin = FindChild( CFindStringsLayout::MX_FSI_MIN_EDIT );
			const std::wstring wsMin = pwMin ? pwMin->GetTextW() : std::wstring();
			uint64_t ui64Min = 0;
			bool bNumber = !wsMin.empty();
			for ( wchar_t wcChar : wsMin ) {
				if ( wcChar < L'0' || wcChar > L'9' || ui64Min > 0xFFFFFFFULL ) {
					bNumber = false;
					break;
				}
				ui64Min = ui64Min * 10 + uint64_t( wcChar - L'0' );
			}
			if ( !bNumber || !ui64Min || ui64Min > 65535 ) {
				_swsError = _DEC_WS_C9CFC78F_The_minimum_string_length_must_be_from_1_to_65535_;
				return false;
			}
			pParms.ui32MinLen = uint32_t( ui64Min );
			auto pcbType = static_cast<lsw::CComboBox *>(FindChild( CFindStringsLayout::MX_FSI_TYPE_COMBO ));
			if ( pcbType ) {
				const LPARAM lpType = pcbType->GetCurSelItemData();
				if ( lpType >= 0 && lpType < LPARAM( CFindStrings::MX_ST_TOTAL ) ) { pParms.stType = CFindStrings::MX_STRING_TYPE( lpType ); }
			}
			pParms.bSelection = Checked( CFindStringsLayout::MX_FSI_SELECTION ) && m_pfspParms->bHasSelection;
			pParms.bShowAdvanced = m_bAdvancedShown;
			pParms.bRequireNull = Checked( CFindStringsLayout::MX_FSI_REQUIRE_NULL );
			pParms.bLetters = Checked( CFindStringsLayout::MX_FSI_LETTERS );
			pParms.bNumbers = Checked( CFindStringsLayout::MX_FSI_NUMBERS );
			pParms.bUnderscores = Checked( CFindStringsLayout::MX_FSI_UNDERSCORES );
			pParms.bSymbols = Checked( CFindStringsLayout::MX_FSI_SYMBOLS );
			pParms.bIntlLetters = Checked( CFindStringsLayout::MX_FSI_INTL_LETTERS );
			pParms.bIntlNumbers = Checked( CFindStringsLayout::MX_FSI_INTL_NUMBERS );
			pParms.bSpaces = Checked( CFindStringsLayout::MX_FSI_SPACES );
			pParms.bLinefeeds = Checked( CFindStringsLayout::MX_FSI_LINEFEEDS );
			pParms.bCustom = Checked( CFindStringsLayout::MX_FSI_CUSTOM );
			auto pwCustom = FindChild( CFindStringsLayout::MX_FSI_CUSTOM_EDIT );
			if ( pwCustom ) { pParms.swsCustom = pwCustom->GetTextW(); }

			CFindStrings fsCheck;
			if ( !fsCheck.Prepare( pParms, _swsError ) ) { return false; }
			(*m_pfspParms->ppParms) = pParms;
			return true;
		}
		catch ( ... ) {
			_swsError = _DEC_WS_F39F91A5_Out_of_memory_;
			return false;
		}
	}

	/**
	 * Shows or hides the advanced options, resizing the dialog.
	 *
	 * \param _bShow If true, the advanced options are shown.
	 **/
	void CFindStringsDialog::ShowAdvanced( bool _bShow ) {
		if ( _bShow == m_bAdvancedShown ) { return; }
		m_bAdvancedShown = _bShow;
		const WORD wAdvanced[] = {
			CFindStringsLayout::MX_FSI_REQUIRE_NULL,
			CFindStringsLayout::MX_FSI_MATCH_GROUP,
			CFindStringsLayout::MX_FSI_LETTERS,
			CFindStringsLayout::MX_FSI_NUMBERS,
			CFindStringsLayout::MX_FSI_UNDERSCORES,
			CFindStringsLayout::MX_FSI_SYMBOLS,
			CFindStringsLayout::MX_FSI_CUSTOM,
			CFindStringsLayout::MX_FSI_INTL_LETTERS,
			CFindStringsLayout::MX_FSI_INTL_NUMBERS,
			CFindStringsLayout::MX_FSI_SPACES,
			CFindStringsLayout::MX_FSI_LINEFEEDS,
			CFindStringsLayout::MX_FSI_CUSTOM_EDIT,
		};
		for ( auto wId : wAdvanced ) {
			auto pwThis = FindChild( wId );
			if ( pwThis ) { ::ShowWindow( pwThis->Wnd(), _bShow ? SW_SHOW : SW_HIDE ); }
		}
		const INT iDelta = _bShow ? m_iAdvancedHeight : -m_iAdvancedHeight;
		for ( auto wId : { WORD( CFindStringsLayout::MX_FSI_FIND ), WORD( CFindStringsLayout::MX_FSI_CANCEL ) } ) {
			RECT rThis;
			auto pwThis = FindChild( wId );
			if ( pwThis && ControlRect( wId, rThis ) ) {
				::SetWindowPos( pwThis->Wnd(), NULL, rThis.left, rThis.top + iDelta, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE );
			}
		}
		RECT rWindow;
		if ( ::GetWindowRect( Wnd(), &rWindow ) ) {
			::SetWindowPos( Wnd(), NULL, 0, 0, rWindow.right - rWindow.left, rWindow.bottom - rWindow.top + iDelta,
				SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE );
		}
		auto pwToggle = FindChild( CFindStringsLayout::MX_FSI_ADVANCED_TOGGLE );
		if ( pwToggle ) {
			const wchar_t wcText[] = { _bShow ? L'-' : L'+', L'\0' };
			pwToggle->SetTextW( wcText );
		}
		::InvalidateRect( Wnd(), nullptr, TRUE );
	}

	/**
	 * Enables the controls that apply to the current settings.
	 **/
	void CFindStringsDialog::UpdateControls() {
		auto pwSel = FindChild( CFindStringsLayout::MX_FSI_SELECTION );
		if ( pwSel ) { ::EnableWindow( pwSel->Wnd(), (m_pfspParms && m_pfspParms->bHasSelection) ? TRUE : FALSE ); }
		auto pwCustom = FindChild( CFindStringsLayout::MX_FSI_CUSTOM_EDIT );
		if ( pwCustom ) { ::EnableWindow( pwCustom->Wnd(), Checked( CFindStringsLayout::MX_FSI_CUSTOM ) ? TRUE : FALSE ); }
	}

	/**
	 * Determines whether a radio button or check box is checked.
	 *
	 * \param _wId The ID of the control.
	 * \return Returns true if the control exists and is checked.
	 **/
	bool CFindStringsDialog::Checked( WORD _wId ) {
		auto pwThis = FindChild( _wId );
		return pwThis && pwThis->IsChecked();
	}

	/**
	 * Checks or unchecks a radio button or check box.
	 *
	 * \param _wId The ID of the control.
	 * \param _bCheck Whether to check it.
	 **/
	void CFindStringsDialog::SetChecked( WORD _wId, bool _bCheck ) {
		auto pwThis = FindChild( _wId );
		if ( pwThis ) { pwThis->SetCheck( _bCheck ); }
	}

	/**
	 * Gets the rectangle of a control in the client coordinates of the dialog.
	 *
	 * \param _wId The ID of the control.
	 * \param _rRect Receives the rectangle.
	 * \return Returns true if the control exists.
	 **/
	bool CFindStringsDialog::ControlRect( WORD _wId, RECT &_rRect ) {
		auto pwThis = FindChild( _wId );
		if ( !pwThis || !pwThis->Wnd() || !::GetWindowRect( pwThis->Wnd(), &_rRect ) ) { return false; }
		::MapWindowPoints( HWND_DESKTOP, Wnd(), reinterpret_cast<LPPOINT>(&_rRect), 2 );
		return true;
	}

}	// namespace mx
