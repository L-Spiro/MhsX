#include "MXDisasmEnumDialog.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>


namespace mx {

	CDisasmEnumDialog::CDisasmEnumDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pdData( reinterpret_cast<MX_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _vEnums The enumerations to edit; changed only if the user clicks OK.
	 * \return Returns true if the user clicked OK.
	 **/
	bool CDisasmEnumDialog::Show( CWidget * _pwParent, std::vector<CDisasmEnums::MX_ENUM> &_vEnums ) {
		std::vector<CDisasmEnums::MX_ENUM> vCopy = _vEnums;
		MX_DATA dData;
		dData.pvEnums = &vCopy;
		if ( !CDisasmEnumLayout::CreateEnumDialog( _pwParent, reinterpret_cast<uint64_t>(&dData) ) ) { return false; }
		_vEnums = std::move( vCopy );
		return true;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmEnumDialog::InitDialog() {
		CWidget * pwText = FindChild( CDisasmEnumLayout::MX_EI_TEXT );
		if ( pwText ) {
			::SendMessageW( pwText->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(::GetStockObject( ANSI_FIXED_FONT )), TRUE );
			if ( m_pdData && m_pdData->pvEnums ) {
				const std::wstring wsText = CDisasmEnums::Text( (*m_pdData->pvEnums) );
				pwText->SetTextW( wsText.c_str() );
			}
			::SetFocus( pwText->Wnd() );
		}
		CParent::InitDialog();
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmEnumDialog::Close() {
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
	CWidget::LSW_HANDLED CDisasmEnumDialog::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CDisasmEnumLayout::MX_EI_OK : {
				Accept();
				break;
			}
			case CDisasmEnumLayout::MX_EI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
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
	CWidget::LSW_HANDLED CDisasmEnumDialog::MenuCommand( WORD _wId ) {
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
	 * Parses the text and closes the dialog, or shows the first error.
	 **/
	void CDisasmEnumDialog::Accept() {
		if ( !m_pdData || !m_pdData->pvEnums ) {
			::EndDialog( Wnd(), FALSE );
			return;
		}
		try {
			CWidget * pwText = FindChild( CDisasmEnumLayout::MX_EI_TEXT );
			const std::wstring wsText = pwText ? pwText->GetTextW() : std::wstring();
			std::wstring wsError;
			size_t sLine = 0;
			if ( CDisasmEnums::Parse( wsText, (*m_pdData->pvEnums), wsError, sLine ) ) {
				::EndDialog( Wnd(), TRUE );
				return;
			}
			std::wstring wsShow = CSecureWString( _DEC_WS_7CA2A3DC_Line_ );
			wsShow += std::to_wstring( sLine );
			wsShow.push_back( L':' );
			wsShow.push_back( L' ' );
			wsShow += wsError;
			CWidget * pwError = FindChild( CDisasmEnumLayout::MX_EI_ERROR );
			if ( pwError ) { pwError->SetTextW( wsShow.c_str() ); }
			if ( pwText && sLine ) {
				const LRESULT lrStart = ::SendMessageW( pwText->Wnd(), EM_LINEINDEX, WPARAM( sLine - 1 ), 0 );
				if ( lrStart >= 0 ) {
					const LRESULT lrLen = ::SendMessageW( pwText->Wnd(), EM_LINELENGTH, WPARAM( lrStart ), 0 );
					::SendMessageW( pwText->Wnd(), EM_SETSEL, WPARAM( lrStart ), LPARAM( lrStart + lrLen ) );
					::SendMessageW( pwText->Wnd(), EM_SCROLLCARET, 0, 0 );
				}
				::SetFocus( pwText->Wnd() );
			}
		}
		catch ( ... ) { ::EndDialog( Wnd(), FALSE ); }
	}

}	// namespace mx
