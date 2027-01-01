#include "MXEmulationDisasmDialog.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>


namespace mx {

	CEmulationDisasmDialog::CEmulationDisasmDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pdData( reinterpret_cast<MX_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _dData The explanation, and receives the answer.  Closing the dialog without a button answers "Not Now" and
	 *	remembers nothing.
	 * \return Returns true if the Disassembler should be opened.
	 **/
	bool CEmulationDisasmDialog::Show( CWidget * _pwParent, MX_DATA &_dData ) {
		_dData.bOpen = false;
		_dData.bRememberSystem = false;
		_dData.bRememberAll = false;
		if ( !CEmulationDisasmLayout::CreateEmulationDisasmDialog( _pwParent, reinterpret_cast<uint64_t>(&_dData) ) ) {
			_dData.bRememberSystem = false;
			_dData.bRememberAll = false;
			return false;
		}
		return _dData.bOpen;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CEmulationDisasmDialog::InitDialog() {
		CWidget * pwMessage = FindChild( CEmulationDisasmLayout::MX_EDI_MESSAGE );
		if ( pwMessage && pwMessage->Wnd() && m_pdData ) { ::SetWindowTextW( pwMessage->Wnd(), m_pdData->swsMessage.c_str() ); }
		UpdateChecks();
		CParent::InitDialog();
		CWidget * pwOpen = FindChild( CEmulationDisasmLayout::MX_EDI_OPEN );
		if ( pwOpen && pwOpen->Wnd() ) { ::SetFocus( pwOpen->Wnd() ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CEmulationDisasmDialog::Close() {
		::EndDialog( Wnd(), 0 );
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
	CWidget::LSW_HANDLED CEmulationDisasmDialog::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CEmulationDisasmLayout::MX_EDI_OPEN : {
				Answer( true );
				break;
			}
			case CEmulationDisasmLayout::MX_EDI_NOT_NOW : {
				Answer( false );
				break;
			}
			case CEmulationDisasmLayout::MX_EDI_ALL : {
				UpdateChecks();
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
	CWidget::LSW_HANDLED CEmulationDisasmDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDOK : {
				Answer( true );
				return LSW_H_HANDLED;
			}
			case IDCANCEL : { return Close(); }
			default : { break; }
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Closes the dialog with an answer.
	 *
	 * \param _bOpen True to open the Disassembler.
	 **/
	void CEmulationDisasmDialog::Answer( bool _bOpen ) {
		if ( m_pdData ) {
			CWidget * pwAll = FindChild( CEmulationDisasmLayout::MX_EDI_ALL );
			CWidget * pwSystem = FindChild( CEmulationDisasmLayout::MX_EDI_SYSTEM );
			m_pdData->bOpen = _bOpen;
			m_pdData->bRememberAll = pwAll && pwAll->IsChecked();
			m_pdData->bRememberSystem = !m_pdData->bRememberAll && pwSystem && pwSystem->IsChecked();
		}
		::EndDialog( Wnd(), 1 );
	}

	/**
	 * Greys out "Don't ask again for this system." while "Don't ask again." is checked.
	 **/
	void CEmulationDisasmDialog::UpdateChecks() {
		CWidget * pwAll = FindChild( CEmulationDisasmLayout::MX_EDI_ALL );
		CWidget * pwSystem = FindChild( CEmulationDisasmLayout::MX_EDI_SYSTEM );
		if ( pwSystem ) { pwSystem->SetEnabled( !(pwAll && pwAll->IsChecked()) ); }
	}

}	// namespace mx
