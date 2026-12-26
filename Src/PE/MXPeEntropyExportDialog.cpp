#include "MXPeEntropyExportDialog.h"

#include "../Layouts/MXLayoutMacros.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

namespace mx {

	namespace {

		const WORD g_wIncludes[7] = { CEntropyExportLayout::MX_EEI_INC_SUMMARY, CEntropyExportLayout::MX_EEI_INC_PARAMETERS, CEntropyExportLayout::MX_EEI_INC_WINDOWS,
			CEntropyExportLayout::MX_EEI_INC_REGIONS, CEntropyExportLayout::MX_EEI_INC_HIGH, CEntropyExportLayout::MX_EEI_INC_LOW, CEntropyExportLayout::MX_EEI_INC_HISTOGRAMS };

	}	// namespace

	CPeEntropyExportDialog::CPeEntropyExportDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_peExport( reinterpret_cast<CPeEntropy::MX_EXPORT *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _eExport The options to edit; changed only if the user clicks OK.
	 * \return Returns true if the user clicked OK.
	 **/
	bool CPeEntropyExportDialog::Show( CWidget * _pwParent, CPeEntropy::MX_EXPORT &_eExport ) {
		CPeEntropy::MX_EXPORT eCopy = _eExport;
		if ( !CEntropyExportLayout::CreateEntropyExportDialog( _pwParent, &eCopy ) ) { return false; }
		_eExport = eCopy;
		return true;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeEntropyExportDialog::InitDialog() {
		if ( m_peExport ) {
			CWidget * pwFormat = FindChild( CEntropyExportLayout::MX_EEI_FORMAT );
			if ( pwFormat ) {
				const std::wstring wsItems[6] = { _DEC_WS_9E0310DD_CSV, _DEC_WS_86D4F9DB_TSV__tab_separated_, _DEC_WS_5D92C8F1_JSON, _DEC_WS_0B560C68_Plain_text, _DEC_WS_DA357EDD_PNG__graph_image_, _DEC_WS_B572181A_SVG__vector_graph_image_ };
				for ( auto & aItem : wsItems ) { ::SendMessageW( pwFormat->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
				::SendMessageW( pwFormat->Wnd(), CB_SETCURSEL, std::min<uint32_t>( m_peExport->ui32Format, 5 ), 0 );
			}
			CWidget * pwRange = FindChild( CEntropyExportLayout::MX_EEI_RANGE );
			if ( pwRange ) {
				const std::wstring wsItems[4] = { _DEC_WS_E788E342_Entire_analysis_scope, _DEC_WS_1474F307_Visible_graph_range, _DEC_WS_864085D6_Selected_PE_region, _DEC_WS_8F92141C_Selected_analysis_window };
				for ( auto & aItem : wsItems ) { ::SendMessageW( pwRange->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
				::SendMessageW( pwRange->Wnd(), CB_SETCURSEL, std::min<uint32_t>( m_peExport->ui32Range, 3 ), 0 );
			}
			for ( size_t I = 0; I < std::size( g_wIncludes ); ++I ) {
				CWidget * pwCheck = FindChild( g_wIncludes[I] );
				if ( pwCheck ) { pwCheck->SetCheck( (m_peExport->ui32Include & (1U << I)) != 0 ); }
			}
			UpdateIncludes();
		}
		return CParent::InitDialog();
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeEntropyExportDialog::Close() {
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
	CWidget::LSW_HANDLED CPeEntropyExportDialog::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CEntropyExportLayout::MX_EEI_FORMAT : {
				if ( _wCtrlCode == CBN_SELCHANGE ) { UpdateIncludes(); }
				break;
			}
			case CEntropyExportLayout::MX_EEI_OK : {
				if ( !m_peExport ) {
					::EndDialog( Wnd(), FALSE );
					break;
				}
				CPeEntropy::MX_EXPORT eNew;
				eNew.ui32Format = ComboSel( CEntropyExportLayout::MX_EEI_FORMAT, CPeEntropy::MX_EF_SVG );
				eNew.ui32Range = ComboSel( CEntropyExportLayout::MX_EEI_RANGE, CPeEntropy::MX_ER_WINDOW );
				eNew.ui32Include = 0;
				for ( size_t I = 0; I < std::size( g_wIncludes ); ++I ) {
					CWidget * pwCheck = FindChild( g_wIncludes[I] );
					if ( pwCheck && pwCheck->IsChecked() ) { eNew.ui32Include |= 1U << I; }
				}
				const bool bImage = eNew.ui32Format == CPeEntropy::MX_EF_PNG || eNew.ui32Format == CPeEntropy::MX_EF_SVG;
				if ( !bImage && !eNew.ui32Include ) {
					const std::wstring wsTitle = _DEC_WS_4740F363_Export_Entropy_Analysis;
					const std::wstring wsError = _DEC_WS_5FA4EC28_Choose_at_least_one_item_to_include_;
					lsw::CBase::MessageBoxError( Wnd(), wsError.c_str(), wsTitle.c_str() );
					break;
				}
				(*m_peExport) = eNew;
				::EndDialog( Wnd(), TRUE );
				break;
			}
			case CEntropyExportLayout::MX_EEI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
				break;
			}
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND from a menu or accelerator.
	 *
	 * \param _wId The command.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeEntropyExportDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDCANCEL : {}									MX_FALLTHROUGH
			case CEntropyExportLayout::MX_EEI_CANCEL : { return Close(); }
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Enables the Include check boxes for text formats only.
	 **/
	void CPeEntropyExportDialog::UpdateIncludes() {
		const uint32_t ui32Format = ComboSel( CEntropyExportLayout::MX_EEI_FORMAT, CPeEntropy::MX_EF_SVG );
		const bool bText = ui32Format != CPeEntropy::MX_EF_PNG && ui32Format != CPeEntropy::MX_EF_SVG;
		for ( WORD wId : g_wIncludes ) {
			CWidget * pwCheck = FindChild( wId );
			if ( pwCheck ) { ::EnableWindow( pwCheck->Wnd(), bText ? TRUE : FALSE ); }
		}
	}

	/**
	 * Gets the selection of a combo box.
	 *
	 * \param _wId The combo box.
	 * \param _ui32Max The largest valid selection.
	 * \return Returns the selection, or 0.
	 **/
	uint32_t CPeEntropyExportDialog::ComboSel( WORD _wId, uint32_t _ui32Max ) {
		CWidget * pwCombo = FindChild( _wId );
		const LRESULT lrSel = pwCombo ? ::SendMessageW( pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : CB_ERR;
		return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : 0;
	}

}	// namespace mx
