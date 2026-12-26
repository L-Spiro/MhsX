#include "MXPeValidationExportDialog.h"

#include "../Layouts/MXLayoutMacros.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeControls.h"

#include <Base/LSWBase.h>

namespace mx {

	CPeValidationExportDialog::CPeValidationExportDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pveExport( reinterpret_cast<MX_VALIDATION_EXPORT_STATE *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _veExport The state of the dialog; the format and Include choice are updated when the dialog closes.
	 * \return Returns true if a report was saved.
	 **/
	bool CPeValidationExportDialog::Show( CWidget * _pwParent, MX_VALIDATION_EXPORT_STATE &_veExport ) {
		return CValidationExportLayout::CreateValidationExportDialog( _pwParent, &_veExport ) != FALSE;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeValidationExportDialog::InitDialog() {
		if ( m_pveExport ) {
			CWidget * pwFormat = FindChild( CValidationExportLayout::MX_VEI_FORMAT );
			if ( pwFormat ) {
				const std::wstring wsItems[3] = { _DEC_WS_0B560C68_Plain_text, _DEC_WS_9E0310DD_CSV, _DEC_WS_5D92C8F1_JSON };
				for ( auto & aItem : wsItems ) { ::SendMessageW( pwFormat->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
				::SendMessageW( pwFormat->Wnd(), CB_SETCURSEL, std::min<uint32_t>( m_pveExport->ui32Format, 2 ), 0 );
			}
			CWidget * pwInclude = FindChild( CValidationExportLayout::MX_VEI_INCLUDE );
			if ( pwInclude ) {
				const std::wstring wsItems[4] = { _DEC_WS_F674B8B1_All_results, _DEC_WS_C5D0534D_Visible_results, _DEC_WS_8B130C63_Findings_only, _DEC_WS_15A862CB_Selected_results };
				const size_t sItems = m_pveExport->bSelection ? 4 : 3;
				for ( size_t I = 0; I < sItems; ++I ) { ::SendMessageW( pwInclude->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wsItems[I].c_str()) ); }
				::SendMessageW( pwInclude->Wnd(), CB_SETCURSEL, std::min<uint32_t>( m_pveExport->ui32Include, uint32_t( sItems - 1 ) ), 0 );
			}
			CWidget * pwPreview = FindChild( CValidationExportLayout::MX_VEI_PREVIEW );
			if ( pwPreview ) {
				::SendMessageW( pwPreview->Wnd(), EM_SETLIMITTEXT, 0, 0 );
				::SendMessageW( pwPreview->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(CPeControl::Font( CPeControl::MX_F_MONO )), FALSE );
			}
			UpdatePreview();
		}
		return CParent::InitDialog();
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeValidationExportDialog::Close() {
		ReadChoices();
		::EndDialog( Wnd(), FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND.
	 *
	 * \param _wCtrlCode The notification code.
	 * \param _wId The control or command.
	 * \param _pwSrc The source control.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeValidationExportDialog::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			switch ( _wId ) {
				case CValidationExportLayout::MX_VEI_FORMAT : {}				MX_FALLTHROUGH
				case CValidationExportLayout::MX_VEI_INCLUDE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) { UpdatePreview(); }
					break;
				}
				case CValidationExportLayout::MX_VEI_COPY : {
					if ( m_wsReport.size() ) { CPeControl::CopyText( Wnd(), CSecureWString( m_wsReport ) ); }
					break;
				}
				case CValidationExportLayout::MX_VEI_SAVE : {
					ReadChoices();
					if ( m_pveExport && m_pveExport->fSave && m_pveExport->fSave( Wnd(), m_pveExport->ui32Format, m_pveExport->ui32Include ) ) { ::EndDialog( Wnd(), TRUE ); }
					break;
				}
				case CValidationExportLayout::MX_VEI_CLOSE : {
					return Close();
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND from a menu or accelerator.
	 *
	 * \param _wId The command.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeValidationExportDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDCANCEL : {}									MX_FALLTHROUGH
			case CValidationExportLayout::MX_VEI_CLOSE : { return Close(); }
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Rebuilds the report and the preview.
	 **/
	void CPeValidationExportDialog::UpdatePreview() {
		ReadChoices();
		m_wsReport.clear();
		if ( m_pveExport && m_pveExport->fBuild ) {
			try {
				m_wsReport = m_pveExport->fBuild( m_pveExport->ui32Format, m_pveExport->ui32Include );
			}
			catch ( ... ) { m_wsReport.clear(); }
		}
		CWidget * pwPreview = FindChild( CValidationExportLayout::MX_VEI_PREVIEW );
		if ( !pwPreview ) { return; }
		const size_t sMax = 400000;
		std::wstring wsShown;
		wsShown.reserve( std::min( m_wsReport.size(), sMax ) + 64 );
		for ( size_t I = 0; I < m_wsReport.size() && wsShown.size() < sMax; ++I ) {
			const wchar_t wcC = m_wsReport[I];
			if ( wcC == L'\n' && (I == 0 || m_wsReport[I-1] != L'\r') ) { wsShown.push_back( L'\r' ); }
			wsShown.push_back( wcC );
		}
		if ( wsShown.size() >= sMax ) {
			for ( size_t I = 0; I < 2; ++I ) {
				wsShown.push_back( L'\r' );
				wsShown.push_back( L'\n' );
			}
			wsShown += _DEC_WS_C9E70359__The_preview_is_truncated__Copy_and_Save_As_write_the_whole_report__;
		}
		::SetWindowTextW( pwPreview->Wnd(), wsShown.c_str() );
		CWidget * pwCopy = FindChild( CValidationExportLayout::MX_VEI_COPY );
		if ( pwCopy ) { ::EnableWindow( pwCopy->Wnd(), m_wsReport.size() ? TRUE : FALSE ); }
	}

	/**
	 * Reads the format and Include choice into the state.
	 **/
	void CPeValidationExportDialog::ReadChoices() {
		if ( !m_pveExport ) { return; }
		m_pveExport->ui32Format = ComboSel( CValidationExportLayout::MX_VEI_FORMAT, 2 );
		m_pveExport->ui32Include = ComboSel( CValidationExportLayout::MX_VEI_INCLUDE, m_pveExport->bSelection ? 3 : 2 );
	}

	/**
	 * Gets the selection of a combo box.
	 *
	 * \param _wId The combo box.
	 * \param _ui32Max The largest valid selection.
	 * \return Returns the selection, or 0.
	 **/
	uint32_t CPeValidationExportDialog::ComboSel( WORD _wId, uint32_t _ui32Max ) {
		CWidget * pwCombo = FindChild( _wId );
		const LRESULT lrSel = pwCombo ? ::SendMessageW( pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : CB_ERR;
		return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : 0;
	}

}	// namespace mx
