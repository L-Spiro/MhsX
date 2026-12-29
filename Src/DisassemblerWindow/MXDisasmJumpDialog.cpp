#include "MXDisasmJumpDialog.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>


namespace mx {

	CDisasmJumpDialog::CDisasmJumpDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pdData( reinterpret_cast<MX_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _pdvhHost The window whose document is searched.
	 * \param _dData Receives the choice.
	 * \return Returns true if the user chose somewhere to go.
	 **/
	bool CDisasmJumpDialog::Show( CWidget * _pwParent, CDisasmViewHost * _pdvhHost, MX_DATA &_dData ) {
		_dData = MX_DATA();
		_dData.pdvhHost = _pdvhHost;
		if ( !_pdvhHost ) { return false; }
		return CDisasmJumpLayout::CreateJumpDialog( _pwParent, reinterpret_cast<uint64_t>(&_dData) ) != FALSE;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmJumpDialog::InitDialog() {
		CWidget * pwText = FindChild( CDisasmJumpLayout::MX_JI_TEXT );
		CWidget * pwList = FindChild( CDisasmJumpLayout::MX_JI_LIST );
		if ( pwList && pwList->Wnd() && m_pdData && m_pdData->pdvhHost ) {
			RECT rList = {};
			::GetWindowRect( pwList->Wnd(), &rList );
			::MapWindowPoints( NULL, Wnd(), reinterpret_cast<POINT *>(&rList), 2 );
			m_pdtpTable = new( std::nothrow ) CDisasmTablePanel( CPeControl::ChildLayout( CDisasmJumpLayout::MX_JI_TABLE, WS_VSCROLL | WS_BORDER ), this );
			if ( m_pdtpTable && m_pdtpTable->Wnd() ) {
				::SetWindowPos( m_pdtpTable->Wnd(), pwText && pwText->Wnd() ? pwText->Wnd() : NULL, rList.left, rList.top, rList.right - rList.left, rList.bottom - rList.top, SWP_NOACTIVATE );
				m_pdtpTable->SetHost( m_pdData->pdvhHost );
				m_pdtpTable->SetActivated( [this]( const CDisasmTablePanel::MX_ROW &_rRow ) { Choose( _rRow ); } );
				m_pdtpTable->SetKind( CDisasmTablePanel::MX_TK_JUMP );
				m_pdtpTable->SetQuery( std::wstring() );
				if ( pwText && pwText->Wnd() ) { m_pdtpTable->ForwardKeys( pwText->Wnd() ); }
			}
		}
		CParent::InitDialog();
		if ( pwText && pwText->Wnd() ) { ::SetFocus( pwText->Wnd() ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmJumpDialog::Close() {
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
	CWidget::LSW_HANDLED CDisasmJumpDialog::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CDisasmJumpLayout::MX_JI_OK : {
				Accept();
				break;
			}
			case CDisasmJumpLayout::MX_JI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
				break;
			}
			case CDisasmJumpLayout::MX_JI_TEXT : {
				if ( _wCtrlCode == EN_CHANGE && m_pdtpTable ) {
					CWidget * pwText = FindChild( CDisasmJumpLayout::MX_JI_TEXT );
					try {
						m_pdtpTable->SetQuery( pwText ? pwText->GetTextW() : std::wstring() );
					}
					catch ( ... ) {}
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
	CWidget::LSW_HANDLED CDisasmJumpDialog::MenuCommand( WORD _wId ) {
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
	 * Informs the dialog that a child was removed.
	 *
	 * \param _pwChild The child.
	 **/
	void CDisasmJumpDialog::ChildWasRemoved( const CWidget * _pwChild ) {
		if ( m_pdtpTable && static_cast<const CWidget *>(m_pdtpTable) == _pwChild ) { m_pdtpTable = nullptr; }
		CParent::ChildWasRemoved( _pwChild );
	}

	/**
	 * Goes to the selected choice, or to what was typed.
	 **/
	void CDisasmJumpDialog::Accept() {
		if ( !m_pdData ) {
			::EndDialog( Wnd(), FALSE );
			return;
		}
		const CDisasmTablePanel::MX_ROW * prRow = m_pdtpTable ? m_pdtpTable->SelectedRow() : nullptr;
		if ( prRow ) {
			Choose( (*prRow) );
			return;
		}
		try {
			CWidget * pwText = FindChild( CDisasmJumpLayout::MX_JI_TEXT );
			m_pdData->wsTyped = pwText ? pwText->GetTextW() : std::wstring();
		}
		catch ( ... ) { m_pdData->wsTyped.clear(); }
		if ( m_pdData->wsTyped.empty() ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		m_pdData->bChosen = false;
		::EndDialog( Wnd(), TRUE );
	}

	/**
	 * Closes the dialog with a choice.
	 *
	 * \param _rRow The choice.
	 **/
	void CDisasmJumpDialog::Choose( const CDisasmTablePanel::MX_ROW &_rRow ) {
		if ( !m_pdData ) { return; }
		try {
			m_pdData->rChosen = _rRow;
			m_pdData->bChosen = true;
		}
		catch ( ... ) { return; }
		::EndDialog( Wnd(), TRUE );
	}

}	// namespace mx
