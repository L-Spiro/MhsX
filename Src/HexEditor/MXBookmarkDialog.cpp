#include "MXBookmarkDialog.h"
#include "../Strings/MXStringMacros.h"
#include "../Utilities/MXUtilities.h"

#include <Button/LSWColorButton.h>
#include <ComboBox/LSWComboBox.h>
#include <Object/EEObject.h>

#include <algorithm>
#include <cwctype>
#include <string>


namespace mx {

	CBookmarkDialog::CBookmarkDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pbpParms( reinterpret_cast<CBookmarkLayout::MX_BOOKMARK_PARMS *>(_ui64Data) ) {
	}
	CBookmarkDialog::~CBookmarkDialog() {
	}

	// == Functions.
	/**
	 * Handles WM_INITDIALOG.  Fills in the bookmark.
	 *
	 * \return Returns LSW_H_HANDLED (the focus is set here).
	 **/
	CWidget::LSW_HANDLED CBookmarkDialog::InitDialog() {
		CParent::InitDialog();
		if ( m_pbpParms ) {
			try {
				const CBookmarks::MX_BOOKMARK & bBookmark = m_pbpParms->bBookmark;
				if ( m_pbpParms->bEditing ) {
					SetTextW( _DEC_WS_947E1393_Edit_Bookmark.c_str() );
					auto pwOk = FindChild( CBookmarkLayout::MX_BI_OK );
					if ( pwOk ) { pwOk->SetTextW( _DEC_WS_1F4A4235__Update.c_str() ); }
				}
				auto pwName = FindChild( CBookmarkLayout::MX_BI_NAME_EDIT );
				if ( pwName ) { pwName->SetTextW( bBookmark.swsName.c_str() ); }

				auto pcbType = static_cast<lsw::CComboBox *>(FindChild( CBookmarkLayout::MX_BI_TYPE_COMBO ));
				if ( pcbType ) {
					for ( uint32_t I = 0; CBookmarks::ValidType( I ); ++I ) {
						const INT iIdx = pcbType->AddString( CBookmarks::TypeName( I, true ).c_str() );
						if ( iIdx >= 0 ) { pcbType->SetItemData( iIdx, static_cast<LPARAM>(I) ); }
					}
					pcbType->SetCurSelByItemData( static_cast<LPARAM>(CBookmarks::ValidType( bBookmark.ui32Type ) ? bBookmark.ui32Type : uint32_t( CUtilities::MX_DT_UINT8 )) );
				}
				auto pcbArray = static_cast<lsw::CComboBox *>(FindChild( CBookmarkLayout::MX_BI_ARRAY_COMBO ));
				if ( pcbArray ) {
					pcbArray->AddString( _DEC_WS_070BE925__none_.c_str() );
					if ( bBookmark.ui32ArraySize ) { pcbArray->SetTextW( std::to_wstring( bBookmark.ui32ArraySize ).c_str() ); }
					else { pcbArray->SetCurSel( 0 ); }
				}

				auto pwMove = FindChild( CBookmarkLayout::MX_BI_MOVE_CHECK );
				if ( pwMove ) { pwMove->SetCheck( bBookmark.bMoveWithCursor ); }
				auto pwCustom = FindChild( CBookmarkLayout::MX_BI_CUSTOM_COLOR_CHECK );
				if ( pwCustom ) { pwCustom->SetCheck( bBookmark.bCustomColor ); }
				auto pcbFore = static_cast<lsw::CColorButton *>(FindChild( CBookmarkLayout::MX_BI_FORE_COLOR ));
				if ( pcbFore ) { pcbFore->SetColor( bBookmark.crFore ); }
				auto pcbBack = static_cast<lsw::CColorButton *>(FindChild( CBookmarkLayout::MX_BI_BACK_COLOR ));
				if ( pcbBack ) { pcbBack->SetColor( bBookmark.crBack ); }
				auto pwLittle = FindChild( CBookmarkLayout::MX_BI_LITTLE_RADIO );
				if ( pwLittle ) { pwLittle->SetCheck( !bBookmark.bBigEndian ); }
				auto pwBig = FindChild( CBookmarkLayout::MX_BI_BIG_RADIO );
				if ( pwBig ) { pwBig->SetCheck( bBookmark.bBigEndian ); }

				auto pwStart = FindChild( CBookmarkLayout::MX_BI_START_VALUE );
				if ( pwStart ) { pwStart->SetTextW( NumberText( bBookmark.ui64Start + m_pbpParms->ui64Bias ).c_str() ); }
			}
			catch ( ... ) {}
			UpdateSize();
			UpdateColorControls();
		}
		auto pwName = FindChild( CBookmarkLayout::MX_BI_NAME_EDIT );
		if ( pwName ) {
			pwName->SetFocus();
			::SendMessageW( pwName->Wnd(), EM_SETSEL, 0, -1 );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.  Closes the dialog as Cancel.
	 *
	 * \return Returns LSW_H_HANDLED.
	 **/
	CWidget::LSW_HANDLED CBookmarkDialog::Close() {
		::EndDialog( Wnd(), FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND.  Add/Update checks and returns the bookmark; Cancel closes the dialog; changes to the type and array size
	 *	update the size shown.
	 *
	 * \param _wCtrlCode 0 = from menu, 1 = from accelerator; otherwise a control notification code.
	 * \param _wId The identifier for the command or control.
	 * \param _pwSrc The source control for control notifications; otherwise nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarkDialog::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CBookmarkLayout::MX_BI_TYPE_COMBO : {}		MX_FALLTHROUGH
			case CBookmarkLayout::MX_BI_ARRAY_COMBO : {
				if ( _wCtrlCode == CBN_SELCHANGE ) {
					auto pcbArray = static_cast<lsw::CComboBox *>(FindChild( CBookmarkLayout::MX_BI_ARRAY_COMBO ));
					if ( _wId == CBookmarkLayout::MX_BI_ARRAY_COMBO && pcbArray && pcbArray->GetCurSel() == 0 ) {
						pcbArray->SetTextW( _DEC_WS_070BE925__none_.c_str() );
					}
					UpdateSize();
				}
				else if ( _wCtrlCode == CBN_EDITCHANGE ) { UpdateSize(); }
				break;
			}
			case CBookmarkLayout::MX_BI_CUSTOM_COLOR_CHECK : {
				UpdateColorControls();
				break;
			}
			case CBookmarkLayout::MX_BI_OK : {
				if ( !m_pbpParms ) {
					::EndDialog( Wnd(), FALSE );
					break;
				}
				uint32_t ui32Array = 0;
				if ( !GetArraySize( ui32Array, true ) ) { break; }
				try {
					CBookmarks::MX_BOOKMARK bNew = m_pbpParms->bBookmark;
					auto pwName = FindChild( CBookmarkLayout::MX_BI_NAME_EDIT );
					bNew.swsName = pwName ? CSecureWString( pwName->GetTextW() ) : CSecureWString();
					bNew.ui32Type = SelectedType();
					bNew.ui32ArraySize = ui32Array;
					bNew.ui64Size = CBookmarks::SizeOf( bNew.ui32Type, bNew.ui32ArraySize );
					if ( bNew.ui64Start > m_pbpParms->ui64DataSize || bNew.ui64Size > m_pbpParms->ui64DataSize - bNew.ui64Start ) {
						lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_55427716_The_bookmark_extends_past_the_end_of_the_data_.c_str(), _DEC_WS_2314F04B_Bookmark.c_str() );
						auto pwArray = FindChild( CBookmarkLayout::MX_BI_ARRAY_COMBO );
						if ( pwArray ) { pwArray->SetFocus(); }
						break;
					}
					bNew.bMoveWithCursor = Checked( CBookmarkLayout::MX_BI_MOVE_CHECK );
					bNew.bCustomColor = Checked( CBookmarkLayout::MX_BI_CUSTOM_COLOR_CHECK );
					auto pcbFore = static_cast<lsw::CColorButton *>(FindChild( CBookmarkLayout::MX_BI_FORE_COLOR ));
					if ( pcbFore ) { bNew.crFore = pcbFore->GetColor(); }
					auto pcbBack = static_cast<lsw::CColorButton *>(FindChild( CBookmarkLayout::MX_BI_BACK_COLOR ));
					if ( pcbBack ) { bNew.crBack = pcbBack->GetColor(); }
					bNew.bBigEndian = Checked( CBookmarkLayout::MX_BI_BIG_RADIO );
					m_pbpParms->bBookmark = std::move( bNew );
				}
				catch ( ... ) {
					::EndDialog( Wnd(), FALSE );
					break;
				}
				::EndDialog( Wnd(), TRUE );
				break;
			}
			case CBookmarkLayout::MX_BI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
				break;
			}
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND from a menu (Escape).
	 *
	 * \param _wId The menu command identifier.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CBookmarkDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDCANCEL : {}								MX_FALLTHROUGH
			case CBookmarkLayout::MX_BI_CANCEL : {
				return Close();
			}
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Gets the selected type.
	 *
	 * \return Returns the type (a CBookmarks::MX_TYPES value).
	 **/
	uint32_t CBookmarkDialog::SelectedType() const {
		auto pcbType = static_cast<const lsw::CComboBox *>(FindChild( CBookmarkLayout::MX_BI_TYPE_COMBO ));
		if ( !pcbType ) { return CUtilities::MX_DT_UINT8; }
		const LPARAM lpType = pcbType->GetCurSelItemData();
		return (lpType >= 0 && CBookmarks::ValidType( uint32_t( lpType ) )) ? uint32_t( lpType ) : uint32_t( CUtilities::MX_DT_UINT8 );
	}

	/**
	 * Reads the array size.  "(none)" and an empty box mean no array.
	 *
	 * \param _ui32Size Receives the array size (0 for none).
	 * \param _bShowErrors If true, errors are shown in a message box and the control is given the focus.
	 * \return Returns true if the array size is valid.
	 **/
	bool CBookmarkDialog::GetArraySize( uint32_t &_ui32Size, bool _bShowErrors ) {
		_ui32Size = 0;
		auto pwArray = FindChild( CBookmarkLayout::MX_BI_ARRAY_COMBO );
		if ( !pwArray ) { return true; }
		CSecureWString swsTitle, swsError;
		try {
			const std::wstring wsText = pwArray->GetTextW();
			const bool bBlank = std::all_of( wsText.begin(), wsText.end(), []( wchar_t _wcChar ) { return std::iswspace( _wcChar ) != 0; } );
			if ( bBlank || wsText == std::wstring( _DEC_WS_070BE925__none_.c_str() ) ) { return true; }
			ee::CExpEvalContainer::EE_RESULT rResult;
			BOOL bValid = FALSE;
			if ( !pwArray->GetTextAsExpression( rResult, ee::CObject::EE_TF_NONE, &bValid ) ) {
				swsTitle = _DEC_WS_9607671B_Invalid_Expression;
				swsError = _DEC_WS_7605BFA8_The_given_expression_is_invalid_;
			}
			else if ( !bValid ) {
				swsTitle = _DEC_WS_EBFDD36E_Unable_to_Resolve;
				swsError = _DEC_WS_26C9377F_The_given_expression_is_valid_but_unable_to_be_resolved_;
			}
			else {
				auto rCast = ee::CExpEvalContainer::ConvertResult( rResult, ee::EE_NC_UNSIGNED );
				if ( rCast.ncType == ee::EE_NC_UNSIGNED && rCast.u.ui64Val <= 0x7FFFFFFFULL ) {
					_ui32Size = uint32_t( rCast.u.ui64Val );
					return true;
				}
				swsTitle = _DEC_WS_9607671B_Invalid_Expression;
				swsError = _DEC_WS_40F3533F_The_array_size_must_be_a_whole_number_from_0_to_2147483647_;
			}
		}
		catch ( ... ) { return false; }
		if ( _bShowErrors ) {
			lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), swsTitle.c_str() );
			pwArray->SetFocus();
		}
		return false;
	}

	/**
	 * Shows the size of the bookmark given the type and array size.
	 **/
	void CBookmarkDialog::UpdateSize() {
		auto pwSize = FindChild( CBookmarkLayout::MX_BI_SIZE_VALUE );
		if ( !pwSize ) { return; }
		uint32_t ui32Array = 0;
		if ( !GetArraySize( ui32Array, false ) ) {
			pwSize->SetTextW( std::wstring().c_str() );
			return;
		}
		try {
			pwSize->SetTextW( NumberText( CBookmarks::SizeOf( SelectedType(), ui32Array ) ).c_str() );
		}
		catch ( ... ) {}
	}

	/**
	 * Enables the color buttons if Use Custom Color is checked.
	 **/
	void CBookmarkDialog::UpdateColorControls() {
		const BOOL bEnable = Checked( CBookmarkLayout::MX_BI_CUSTOM_COLOR_CHECK ) ? TRUE : FALSE;
		const WORD wIds[] = { CBookmarkLayout::MX_BI_FORE_LABEL, CBookmarkLayout::MX_BI_FORE_COLOR, CBookmarkLayout::MX_BI_BACK_LABEL, CBookmarkLayout::MX_BI_BACK_COLOR };
		for ( WORD wId : wIds ) {
			auto pwThis = FindChild( wId );
			if ( pwThis ) { pwThis->SetEnabled( bEnable ); }
		}
	}

	/**
	 * Determines whether a check box or radio button is checked.
	 *
	 * \param _wId The control.
	 * \return Returns true if it is checked.
	 **/
	bool CBookmarkDialog::Checked( WORD _wId ) const {
		auto pwThis = FindChild( _wId );
		return pwThis && pwThis->IsChecked();
	}

	/**
	 * Formats a number as "123 (0x7B)".
	 *
	 * \param _ui64Value The number.
	 * \return Returns the text.
	 **/
	CSecureWString CBookmarkDialog::NumberText( uint64_t _ui64Value ) {
		CSecureWString swsText;
		try {
			swsText = std::to_wstring( _ui64Value );
			swsText.push_back( L' ' );
			swsText.push_back( L'(' );
			swsText.push_back( L'0' );
			swsText.push_back( L'x' );
			const char * pcHex = CUtilities::ToHex( _ui64Value, 1, false );
			for ( const char * pcThis = pcHex; pcThis && (*pcThis); ++pcThis ) { swsText.push_back( wchar_t( (*pcThis) ) ); }
			swsText.push_back( L')' );
		}
		catch ( ... ) {}
		return swsText;
	}

}	// namespace mx
