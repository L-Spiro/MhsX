#include "MXNewPointerSearchWindow.h"
#include "../Layouts/MXMainWindowLayout.h"
#include "../Layouts/MXNewPointerSearchLayout.h"
#include "../MainWindow/MXMhsMainWindow.h"
#include "../Strings/MXStringDecoder.h"
#include "../System/MXSystem.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <Base/LSWBase.h>
#include <Button/LSWButton.h>
#include <CheckButton/LSWCheckButton.h>
#include <ComboBox/LSWComboBox.h>
#include <Expressions/LSWExpression.h>
#include <Object/EEObject.h>
#include <Static/LSWStatic.h>


namespace mx {

	// == Members.
	/** The values of the dialog that are kept between uses. */
	CNewPointerSearchWindow::MX_SEARCH_WIN_DATA CNewPointerSearchWindow::m_swdData;

	CNewPointerSearchWindow::CNewPointerSearchWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pmhMemHack( reinterpret_cast<CMemHack *>(_ui64Data) ),
		m_bLastTypeExpressionWasEmpty( true ) {
	}

	// == Functions.
	/**
	 * The WM_INITDIALOG handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CNewPointerSearchWindow::InitDialog() {
		try {
			CWidget * pwLabel = FindChild( CNewPointerSearchLayout::MX_NPSI_PTR_SIZE_VAL_LABEL );
			if ( pwLabel ) {
				CSecureWString swsType;
				CUtilities::PrintDataType( swsType, PointerSize() == sizeof( uint32_t ) ? CUtilities::MX_DT_UINT32 : CUtilities::MX_DT_UINT64,
					CUtilities::Options.dwDataTypeOptions & CUtilities::MX_DTO_CODENAMES );
				pwLabel->SetTextW( swsType.c_str() );
			}

			CComboBox * pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EVALUATION_TYPE_COMBO ));
			if ( pcbCombo ) {
				static const CUtilities::MX_EVAL_TYPES etTypes[] = {
					CUtilities::MX_ET_EXACT,
					CUtilities::MX_ET_NOT_EQUAL_TO,
					CUtilities::MX_ET_RANGE,
					CUtilities::MX_ET_GREATER_THAN,
					CUtilities::MX_ET_LESS_THAN,
					CUtilities::MX_ET_UNKNOWN,
					CUtilities::MX_ET_QUICK_EXP,
				};
				for ( size_t I = 0; I < std::size( etTypes ); ++I ) {
					CSecureWString swsTmp;
					CUtilities::EvaluationTypeToString( etTypes[I], swsTmp );
					INT iIndex = pcbCombo->AddString( swsTmp.c_str() );
					pcbCombo->SetItemData( iIndex, etTypes[I] );
				}
				pcbCombo->AutoSetMinListWidth();
				if ( pcbCombo->SetCurSelByItemData( m_swdData.uiEvalType ) == CB_ERR ) {
					pcbCombo->SetCurSelByItemData( CUtilities::MX_ET_EXACT );
				}
			}

			if ( m_pmhMemHack ) {
				CCheckButton * pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_SAO_CHECK ));
				if ( pcbCheck ) {
					pcbCheck->CheckButton( m_pmhMemHack->Options().bSameAsOriginal ? BST_CHECKED : BST_UNCHECKED );
				}

				pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_FROM_COMBO ));
				if ( pcbCombo ) {
					CUtilities::FillComboWithStrings( pcbCombo, m_pmhMemHack->Options().vFromHistory, 0 );
					if ( m_pmhMemHack->Options().wsFromText.size() == 0 ) {
						uintptr_t uiptrTemp = reinterpret_cast<uintptr_t>(mx::CSystem::GetSystemInfo().lpMinimumApplicationAddress);
						std::string sTemp = CUtilities::ToHex( uiptrTemp, 4 );
						pcbCombo->SetTextA( sTemp.c_str() );
					}
					else {
						pcbCombo->SetTextW( m_pmhMemHack->Options().wsFromText.c_str() );
					}
					pcbCombo->SetTreatAsHex( TRUE );
					pcbCombo->AutoSetMinListWidth();
				}

				pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_TO_COMBO ));
				if ( pcbCombo ) {
					for ( size_t I = 0; I < m_pmhMemHack->Options().vToHistory.size(); ++I ) {
						pcbCombo->AddString( m_pmhMemHack->Options().vToHistory[I].c_str() );
					}
					if ( m_pmhMemHack->Options().wsToText.size() == 0 ) {
						uintptr_t uiptrTemp = reinterpret_cast<uintptr_t>(mx::CSystem::GetSystemInfo().lpMaximumApplicationAddress);
						std::string sTemp = CUtilities::ToHex( uiptrTemp + 1ULL, 4 );
						pcbCombo->SetTextA( sTemp.c_str() );
					}
					else {
						pcbCombo->SetTextW( m_pmhMemHack->Options().wsToText.c_str() );
					}
					pcbCombo->SetTreatAsHex( TRUE );
					pcbCombo->AutoSetMinListWidth();
				}
			}

			CCheckButton * pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_INVERT ));
			if ( pcbCheck ) { pcbCheck->CheckButton( m_swdData.bInvertResults ? BST_CHECKED : BST_UNCHECKED ); }
			pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_STATIC_ONLY ));
			if ( pcbCheck ) { pcbCheck->CheckButton( m_swdData.bStaticOnly ? BST_CHECKED : BST_UNCHECKED ); }
			pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_MISALIGNED ));
			if ( pcbCheck ) { pcbCheck->CheckButton( m_swdData.bMisaligned ? BST_CHECKED : BST_UNCHECKED ); }

			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_RVAL_COMBO ));
			if ( pcbCombo ) {
				for ( size_t I = 0; I < m_swdData.vRValHistory.size(); ++I ) {
					pcbCombo->AddString( m_swdData.vRValHistory[I].c_str() );
				}
				pcbCombo->SetTextW( m_swdData.wsRValText.c_str() );
				pcbCombo->SetTreatAsHex( TRUE );
				pcbCombo->AutoSetMinListWidth();
			}

			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EXP_COMBO ));
			if ( pcbCombo ) {
				for ( size_t I = 0; I < m_swdData.vExpHistory.size(); ++I ) {
					pcbCombo->AddString( m_swdData.vExpHistory[I].c_str() );
				}
				pcbCombo->SetTextW( m_swdData.wsExpText.c_str() );
				pcbCombo->AutoSetMinListWidth();
			}

			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_LVAL_COMBO ));
			if ( pcbCombo ) {
				for ( size_t I = 0; I < m_swdData.vLValHistory.size(); ++I ) {
					pcbCombo->AddString( m_swdData.vLValHistory[I].c_str() );
				}
				pcbCombo->SetTextW( m_swdData.wsLValText.c_str() );
				pcbCombo->SetTreatAsHex( TRUE );
				pcbCombo->AutoSetMinListWidth();
				pcbCombo->SetFocus();
			}

			CWidget * pwButton = FindChild( CNewPointerSearchLayout::MX_NPSI_GENERAL_SEARCH_OPTIONS_BUTTON );
			if ( pwButton ) { pwButton->SetEnabled( m_pmhMemHack != nullptr ); }

			UpdateDialog();
		}
		catch ( ... ) {}
		return CMainWindow::InitDialog();
	}

	/**
	 * The WM_COMMAND handler.
	 *
	 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
	 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
	 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CNewPointerSearchWindow::Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) {
		switch ( _wId ) {
			case CNewPointerSearchLayout::MX_NPSI_CANCEL : {
				return Close();
			}
			case CNewPointerSearchLayout::MX_NPSI_OK : {
				CSecureWString swsError;
				CSearcher::MX_SEARCH_PARMS spParms;
				if ( !DialogContentsAreValid( swsError, spParms ) ) {
					lsw::CBase::MessageBoxError( Wnd(), swsError.c_str() );
					break;
				}
				SaveDialogData( m_swdData );
				CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
				if ( pmmwMain ) {
					pmmwMain->Search( &spParms, this, true, nullptr );
				}
				return Close();
			}
			case CNewPointerSearchLayout::MX_NPSI_GENERAL_SEARCH_OPTIONS_BUTTON : {
				CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
				if ( pmmwMain ) {
					pmmwMain->ShowOptions( pmmwMain->SearchOptionsPage() );
					UpdateDialog();
				}
				break;
			}
			case CNewPointerSearchLayout::MX_NPSI_STATIC_ONLY : {}
			case CNewPointerSearchLayout::MX_NPSI_MISALIGNED : {}
			case CNewPointerSearchLayout::MX_NPSI_INVERT : {
				if ( _wCtrlCode == BN_CLICKED ) { UpdateDialog(); }
				break;
			}
			case CNewPointerSearchLayout::MX_NPSI_EXP_COMBO : {
				if ( _wCtrlCode == CBN_EDITCHANGE || _wCtrlCode == CBN_SELCHANGE ) {
					CComboBox * pcbExpCombo = static_cast<CComboBox *>(FindChild( _wId ));
					if ( pcbExpCombo ) {
						m_bLastTypeExpressionWasEmpty = pcbExpCombo->GetTextW().size() == 0;
					}
					UpdateDialog();
				}
				break;
			}
			case CNewPointerSearchLayout::MX_NPSI_EVALUATION_TYPE_COMBO : {
				if ( _wCtrlCode == CBN_SELCHANGE ) { UpdateDialog(); }
				break;
			}
			case CNewPointerSearchLayout::MX_NPSI_LVAL_COMBO : {}
			case CNewPointerSearchLayout::MX_NPSI_RVAL_COMBO : {}
			case CNewPointerSearchLayout::MX_NPSI_FROM_COMBO : {}
			case CNewPointerSearchLayout::MX_NPSI_TO_COMBO : {
				if ( _wCtrlCode == CBN_EDITCHANGE || _wCtrlCode == CBN_SELCHANGE ) { UpdateDialog(); }
				break;
			}
		}
		return CMainWindow::Command( _wCtrlCode, _wId, _pwSrc );
	}

	/**
	 * The WM_CLOSE handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CNewPointerSearchWindow::Close() {
		::EndDialog( Wnd(), 0 );
		return LSW_H_HANDLED;
	}

	/**
	 * Saves the current dialog values.
	 *
	 * \param _swdData Receives the values.
	 **/
	void CNewPointerSearchWindow::SaveDialogData( MX_SEARCH_WIN_DATA &_swdData ) {
		try {
			CComboBox * pcbCombo;
			if ( m_pmhMemHack ) {
				MX_OPTIONS oOpts = m_pmhMemHack->Options();
				CCheckButton * pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_SAO_CHECK ));
				if ( pcbCheck ) { oOpts.bSameAsOriginal = pcbCheck->IsChecked(); }

				pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_FROM_COMBO ));
				if ( pcbCombo ) {
					oOpts.wsFromText = pcbCombo->GetTextW();
					CUtilities::AddOrMove( oOpts.vFromHistory, oOpts.wsFromText );
				}
				pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_TO_COMBO ));
				if ( pcbCombo ) {
					oOpts.wsToText = pcbCombo->GetTextW();
					CUtilities::AddOrMove( oOpts.vToHistory, oOpts.wsToText );
				}
				m_pmhMemHack->SetOptions( oOpts );
			}

			CCheckButton * pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_INVERT ));
			_swdData.bInvertResults = pcbCheck && pcbCheck->IsChecked();
			pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_STATIC_ONLY ));
			_swdData.bStaticOnly = pcbCheck && pcbCheck->IsChecked();
			pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_MISALIGNED ));
			_swdData.bMisaligned = pcbCheck && pcbCheck->IsChecked();

			LPARAM lpEval = CUtilities::MX_ET_EXACT;
			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EVALUATION_TYPE_COMBO ));
			if ( pcbCombo ) {
				lpEval = pcbCombo->GetCurSelItemData();
				_swdData.uiEvalType = static_cast<uint32_t>(lpEval);
			}

			auto AddHistory = []( std::vector<std::wstring> &_vHistory, const std::wstring &_wsText ) {
				if ( _wsText.empty() ) { return; }
				auto aFound = std::find( _vHistory.begin(), _vHistory.end(), _wsText );
				if ( aFound != _vHistory.end() ) { _vHistory.erase( aFound ); }
				_vHistory.insert( _vHistory.begin(), _wsText );
				if ( _vHistory.size() > 100 ) { _vHistory.resize( 100 ); }
			};

			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_LVAL_COMBO ));
			if ( pcbCombo ) {
				_swdData.wsLValText = pcbCombo->GetTextW();
				AddHistory( _swdData.vLValHistory, _swdData.wsLValText );
			}
			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_RVAL_COMBO ));
			if ( pcbCombo ) {
				_swdData.wsRValText = pcbCombo->GetTextW();
				AddHistory( _swdData.vRValHistory, _swdData.wsRValText );
			}
			pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EXP_COMBO ));
			if ( pcbCombo ) {
				_swdData.wsExpText = pcbCombo->GetTextW();
				if ( !m_bLastTypeExpressionWasEmpty || lpEval == CUtilities::MX_ET_QUICK_EXP ) {
					AddHistory( _swdData.vExpHistory, _swdData.wsExpText );
				}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Validates the dialog and creates the search parameters.
	 *
	 * \param _wsError Receives the error if the dialog is not valid.
	 * \param _spParmsIfValid Receives the search parameters if the dialog is valid.
	 * \return Returns true if the dialog is valid.
	 **/
	bool CNewPointerSearchWindow::DialogContentsAreValid( CSecureWString &_wsError, CSearcher::MX_SEARCH_PARMS &_spParmsIfValid ) {
		_spParmsIfValid.stType = CUtilities::MX_ST_POINTER_SEARCH;
		_spParmsIfValid.pbAbort = nullptr;
		_spParmsIfValid.iThreadPriority = THREAD_PRIORITY_NORMAL;
		::ZeroMemory( &_spParmsIfValid.dtLVal, sizeof( _spParmsIfValid.dtLVal ) );
		::ZeroMemory( &_spParmsIfValid.dtRVal, sizeof( _spParmsIfValid.dtRVal ) );
		_spParmsIfValid.ssExpression.clear();
		_spParmsIfValid.dtLVal.dtType = PointerSize() == sizeof( uint32_t ) ? CUtilities::MX_DT_UINT32 : CUtilities::MX_DT_UINT64;
		_spParmsIfValid.dtRVal.dtType = _spParmsIfValid.dtLVal.dtType;
		_spParmsIfValid.bAligned = true;

		if ( !m_pmhMemHack || !m_pmhMemHack->Process().ProcIsOpened() ) {
			_wsError = _DEC_WS_6079DD97_No_process_is_open_;
			return false;
		}

		CComboBox * pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EVALUATION_TYPE_COMBO ));
		if ( !pcbCombo || pcbCombo->GetCurSel() == -1 ) {
			_wsError = _DEC_WS_9A641D40_No_evaluation_type_has_been_selected_;
			return false;
		}
		const LPARAM lpEvalType = pcbCombo->GetCurSelItemData();
		_spParmsIfValid.i32EvalType = static_cast<int32_t>(lpEvalType);

		const uint64_t ui64Max = PointerSize() == sizeof( uint32_t ) ? UINT32_MAX : UINT64_MAX;
		switch ( lpEvalType ) {
			case CUtilities::MX_ET_EXACT : {}
			case CUtilities::MX_ET_NOT_EQUAL_TO : {}
			case CUtilities::MX_ET_GREATER_THAN : {}
			case CUtilities::MX_ET_LESS_THAN : {}
			case CUtilities::MX_ET_RANGE : {
				uint64_t ui64Val = 0;
				if ( !GetTarget( CNewPointerSearchLayout::MX_NPSI_LVAL_COMBO, ui64Val, _wsError, false ) ) { return false; }
				if ( ui64Val > ui64Max ) {
					_wsError = _DEC_WS_1646A9A7_The_target_address_is_too_large_for_a_32_bit_process_;
					return false;
				}
				_spParmsIfValid.dtLVal.u.UInt64 = ui64Val;
				if ( lpEvalType == CUtilities::MX_ET_EXACT && !IsValidTarget( ui64Val ) ) {
					_wsError = _DEC_WS_7648826C_The_target_address_is_not_allocated_memory_in_the_target_process_;
					return false;
				}
				if ( lpEvalType == CUtilities::MX_ET_RANGE ) {
					if ( !GetTarget( CNewPointerSearchLayout::MX_NPSI_RVAL_COMBO, ui64Val, _wsError, true ) ) { return false; }
					if ( ui64Val > ui64Max ) {
						_wsError = _DEC_WS_1646A9A7_The_target_address_is_too_large_for_a_32_bit_process_;
						return false;
					}
					_spParmsIfValid.dtRVal.u.UInt64 = ui64Val;
				}
				break;
			}
			case CUtilities::MX_ET_UNKNOWN : { break; }
			case CUtilities::MX_ET_QUICK_EXP : {
				CSecureString ssExp;
				if ( !VerifyExpression( ssExp, _wsError ) ) { return false; }
				_spParmsIfValid.ssExpression = ssExp;
				break;
			}
			default : {
				_wsError = _DEC_WS_9A641D40_No_evaluation_type_has_been_selected_;
				return false;
			}
		}

		BOOL bIsValid;
		ee::CExpEvalContainer::EE_RESULT rRes;
		pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_FROM_COMBO ));
		if ( !pcbCombo || !pcbCombo->GetTextAsExpression( rRes, ee::CObject::EE_TF_NONE, &bIsValid ) ) {
			_wsError = _DEC_WS_F94C43F0_The_specified_search_range_is_invalid_;
			return false;
		}
		_spParmsIfValid.ui64AddressFrom = CUtilities::ExpEvalResultToDataType( rRes, CUtilities::MX_DT_UINT64 ).u.UInt64;
		pcbCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_TO_COMBO ));
		if ( !pcbCombo || !pcbCombo->GetTextAsExpression( rRes, ee::CObject::EE_TF_NONE, &bIsValid ) ) {
			_wsError = _DEC_WS_F94C43F0_The_specified_search_range_is_invalid_;
			return false;
		}
		_spParmsIfValid.ui64AddressTo = CUtilities::ExpEvalResultToDataType( rRes, CUtilities::MX_DT_UINT64 ).u.UInt64;

		CCheckButton * pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_INVERT ));
		_spParmsIfValid.bInvertResults = pcbCheck && pcbCheck->IsChecked() && lpEvalType != CUtilities::MX_ET_UNKNOWN;
		pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_STATIC_ONLY ));
		_spParmsIfValid.bPtrStaticOnly = pcbCheck && pcbCheck->IsChecked();
		pcbCheck = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_MISALIGNED ));
		_spParmsIfValid.bPtrAllowMisaligned = pcbCheck && pcbCheck->IsChecked();
		return true;
	}

	/**
	 * Verifies the Quick Expression.
	 *
	 * \param _sExpression Receives the expression if it is valid.
	 * \param _wsError Receives the error if it is not valid.
	 * \return Returns true if the expression is valid.
	 **/
	bool CNewPointerSearchWindow::VerifyExpression( CSecureString &_sExpression, CSecureWString &_wsError ) {
		try {
			CComboBox * pcbExpCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EXP_COMBO ));
			if ( !pcbExpCombo ) {
				_wsError = _DEC_WS_02BBA31E_Invalid_expression_;
				return false;
			}
			std::string sText = pcbExpCombo->GetTextA();
			if ( sText.empty() ) {
				_wsError = _DEC_WS_02BBA31E_Invalid_expression_;
				return false;
			}
			CExpression eExp;
			if ( !eExp.SetExpression( sText.c_str() ) || !eExp.GetContainer() ) {
				_wsError = _DEC_WS_02BBA31E_Invalid_expression_;
				return false;
			}
			if ( !eExp.GetContainer()->HasAccessToUserData() ) {
				_wsError = _DEC_WS_3CF0B31C_Expression_Must_Use___;
				return false;
			}
			_sExpression = sText;
			return true;
		}
		catch ( ... ) {
			_wsError = _DEC_WS_02BBA31E_Invalid_expression_;
			return false;
		}
	}

	/**
	 * Reads a target address from a combo box.
	 *
	 * \param _wId The ID of the combo box.
	 * \param _ui64Value Receives the address.
	 * \param _wsError Receives the error if the address cannot be read.
	 * \param _bIncomplete If true, an empty combo box is reported as an incomplete range.
	 * \return Returns true if the address was read.
	 **/
	bool CNewPointerSearchWindow::GetTarget( WORD _wId, uint64_t &_ui64Value, CSecureWString &_wsError, bool _bIncomplete ) {
		CComboBox * pcbCombo = static_cast<CComboBox *>(FindChild( _wId ));
		if ( !pcbCombo ) {
			_wsError = _DEC_WS_83B9CBC3_Invalid_Data;
			return false;
		}
		BOOL bIsValid = FALSE;
		ee::CExpEvalContainer::EE_RESULT rRes;
		if ( !pcbCombo->GetTextAsExpression( rRes, ee::CObject::EE_TF_NONE, &bIsValid ) ) {
			if ( bIsValid ) { _wsError = _DEC_WS_BDC62AA7_The_specified_value_is_invalid_; }
			else if ( _bIncomplete ) { _wsError = _DEC_WS_14F91708_The_range_of_values_to_find_is_incomplete_; }
			else { _wsError = _DEC_WS_3A9BBB6B_No_search_value_has_been_specified_; }
			return false;
		}
		_ui64Value = CUtilities::ExpEvalResultToDataType( rRes, CUtilities::MX_DT_UINT64 ).u.UInt64;
		return true;
	}

	/**
	 * Updates the labels, the enabled controls, the Quick Expression, and the description.
	 **/
	void CNewPointerSearchWindow::UpdateDialog() {
		try {
			CComboBox * pcbEvalCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EVALUATION_TYPE_COMBO ));
			const LPARAM lpEval = pcbEvalCombo ? pcbEvalCombo->GetCurSelItemData() : CUtilities::MX_ET_EXACT;
			CCheckButton * pcbInvert = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_INVERT ));
			CCheckButton * pcbStatic = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_STATIC_ONLY ));
			CCheckButton * pcbMisaligned = static_cast<CCheckButton *>(FindChild( CNewPointerSearchLayout::MX_NPSI_MISALIGNED ));
			const bool bInvert = pcbInvert && pcbInvert->IsChecked() && lpEval != CUtilities::MX_ET_UNKNOWN;
			const bool bStatic = pcbStatic && pcbStatic->IsChecked();
			const bool bMisaligned = pcbMisaligned && pcbMisaligned->IsChecked();
			const uint32_t ui32PtrSize = PointerSize();

			CSecureWString swsLeft, swsRight;
			bool bLeftEnabled = true, bRightEnabled = false;
			switch ( lpEval ) {
				case CUtilities::MX_ET_EXACT : { swsLeft = _DEC_WS_6FFEDEBB_Target_; break; }
				case CUtilities::MX_ET_NOT_EQUAL_TO : { swsLeft = _DEC_WS_7269432B_Targets_Other_Than_; break; }
				case CUtilities::MX_ET_RANGE : {
					swsLeft = _DEC_WS_DB9D8D46_Target_From_;
					swsRight = _DEC_WS_B09DF1A4_To_;
					bRightEnabled = true;
					break;
				}
				case CUtilities::MX_ET_GREATER_THAN : { swsLeft = _DEC_WS_41B44A0F_Find_Targets_Greater_Than_; break; }
				case CUtilities::MX_ET_LESS_THAN : { swsLeft = _DEC_WS_D63E3478_Find_Targets_Lower_Than_; break; }
				case CUtilities::MX_ET_UNKNOWN : {
					swsLeft = _DEC_WS_00C08F50_Let_Me_Handle_This;
					bLeftEnabled = false;
					break;
				}
				case CUtilities::MX_ET_QUICK_EXP : {
					swsLeft = _DEC_WS_6FFEDEBB_Target_;
					bLeftEnabled = false;
					break;
				}
				default : {}
			}
			CWidget * pwTmp = FindChild( CNewPointerSearchLayout::MX_NPSI_LVAL_LABEL );
			if ( pwTmp ) { pwTmp->SetTextW( swsLeft.c_str() ); }
			pwTmp = FindChild( CNewPointerSearchLayout::MX_NPSI_RVAL_LABEL );
			if ( pwTmp ) { pwTmp->SetTextW( swsRight.c_str() ); }
			pwTmp = FindChild( CNewPointerSearchLayout::MX_NPSI_LVAL_COMBO );
			if ( pwTmp ) { pwTmp->SetEnabled( bLeftEnabled ); }
			pwTmp = FindChild( CNewPointerSearchLayout::MX_NPSI_RVAL_COMBO );
			if ( pwTmp ) { pwTmp->SetEnabled( bRightEnabled ); }
			pwTmp = FindChild( CNewPointerSearchLayout::MX_NPSI_EXP_COMBO );
			if ( pwTmp ) { pwTmp->SetEnabled( lpEval == CUtilities::MX_ET_QUICK_EXP ); }
			if ( pcbInvert ) { pcbInvert->SetEnabled( lpEval != CUtilities::MX_ET_UNKNOWN ); }


			CSecureWString swsText;
			WCHAR wszBuffer[512];
			uint64_t ui64Low = 0, ui64High = 0;
			bool bValuesValid = true;
			switch ( lpEval ) {
				case CUtilities::MX_ET_EXACT : {}
				case CUtilities::MX_ET_NOT_EQUAL_TO : {}
				case CUtilities::MX_ET_GREATER_THAN : {}
				case CUtilities::MX_ET_LESS_THAN : {}
				case CUtilities::MX_ET_RANGE : {
					CSecureWString swsError;
					if ( !GetTarget( CNewPointerSearchLayout::MX_NPSI_LVAL_COMBO, ui64Low, swsError, false ) ||
						(lpEval == CUtilities::MX_ET_RANGE && !GetTarget( CNewPointerSearchLayout::MX_NPSI_RVAL_COMBO, ui64High, swsError, true )) ) {
						swsText = swsError;
						bValuesValid = false;
						break;
					}
					if ( ui32PtrSize == sizeof( uint32_t ) && (ui64Low > UINT32_MAX || ui64High > UINT32_MAX) ) {
						swsText = _DEC_WS_1646A9A7_The_target_address_is_too_large_for_a_32_bit_process_;
						bValuesValid = false;
						break;
					}
					if ( lpEval == CUtilities::MX_ET_RANGE && ui64Low > ui64High ) { std::swap( ui64Low, ui64High ); }
					std::wstring wsLow, wsHigh;
					CUtilities::ToHex( ui64Low, wsLow, ui32PtrSize * 2 );
					CUtilities::ToHex( ui64High, wsHigh, ui32PtrSize * 2 );

					const bool bEqual = (lpEval == CUtilities::MX_ET_EXACT) != bInvert;
					CSecureWString swsFormat;
					switch ( lpEval ) {
						case CUtilities::MX_ET_EXACT : {}
						case CUtilities::MX_ET_NOT_EQUAL_TO : {
							swsFormat = bEqual ? _DEC_WS_E2DD1F49_Find_pointers_that_point_to__s_ : _DEC_WS_D873C7F1_Find_pointers_that_point_anywhere_except__s_;
							break;
						}
						case CUtilities::MX_ET_GREATER_THAN : {
							swsFormat = bInvert ? _DEC_WS_86DDFBFA_Find_pointers_that_point_to__s_or_below_ : _DEC_WS_1904148E_Find_pointers_that_point_above__s_;
							break;
						}
						case CUtilities::MX_ET_LESS_THAN : {
							swsFormat = bInvert ? _DEC_WS_CBDF1286_Find_pointers_that_point_to__s_or_above_ : _DEC_WS_255DAC7E_Find_pointers_that_point_below__s_;
							break;
						}
						default : {
							swsFormat = bInvert ? _DEC_WS_9F10C31C_Find_pointers_that_point_outside_of__s_to__s_ : _DEC_WS_65EBF10E_Find_pointers_that_point_to_an_address_from__s_to__s_;
						}
					}
					std::swprintf( wszBuffer, std::size( wszBuffer ), swsFormat.c_str(), wsLow.c_str(), wsHigh.c_str() );
					swsText = wszBuffer;

					if ( lpEval == CUtilities::MX_ET_EXACT ) {
						if ( !IsValidTarget( ui64Low ) ) {
							swsText.push_back( L' ' );
							swsText += _DEC_WS_7648826C_The_target_address_is_not_allocated_memory_in_the_target_process_;
						}
						else if ( !bMisaligned && (ui64Low & 3ULL) ) {
							swsText.push_back( L' ' );
							swsText += _DEC_WS_575138FA_The_target_address_is_not_a_multiple_of_4__so_Include_Pointers_to_Misaligned_Addresses_must_be_checked_to_find_it_;
						}
					}
					break;
				}
				case CUtilities::MX_ET_UNKNOWN : {
					swsText = _DEC_WS_6C511A56_Find_all_pointers_;
					break;
				}
				case CUtilities::MX_ET_QUICK_EXP : {
					CSecureString ssExp;
					CSecureWString swsError;
					if ( !VerifyExpression( ssExp, swsError ) ) {
						swsText = swsError;
						bValuesValid = false;
					}
					else {
						swsText = bInvert ? _DEC_WS_4D9B69FA_Expression_returns_0_to_add_an_address_ : _DEC_WS_EB543D9B_Expression_returns_non_0_to_add_an_address_;
					}
					break;
				}
				default : {}
			}

			if ( m_bLastTypeExpressionWasEmpty && bValuesValid && lpEval != CUtilities::MX_ET_QUICK_EXP ) {
				CComboBox * pcbExpCombo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_EXP_COMBO ));
				if ( pcbExpCombo ) {
					CSecureString ssExp;
					CreateExpression( ssExp, lpEval, ui64Low, ui64High );
					pcbExpCombo->SetTextA( ssExp.c_str() );
				}
			}

			{
				swsText.push_back( L'\r' );
				swsText.push_back( L'\n' );
				CSecureWString swsType;
				CUtilities::PrintDataType( swsType, ui32PtrSize == sizeof( uint32_t ) ? CUtilities::MX_DT_UINT32 : CUtilities::MX_DT_UINT64,
					CUtilities::Options.dwDataTypeOptions & CUtilities::MX_DTO_CODENAMES );
				CSecureWString swsFormat = _DEC_WS_5FA8C8E8_Each_pointer_is_a__s_and_must_point_to_allocated_memory_in_the_target_process;
				std::swprintf( wszBuffer, std::size( wszBuffer ), swsFormat.c_str(), swsType.c_str() );
				swsText += wszBuffer;
				if ( !bMisaligned ) { swsText += _DEC_WS_B9A3B811___at_an_address_that_is_a_multiple_of_4; }
				swsText.push_back( L'.' );
			}

			{
				swsText.push_back( L'\r' );
				swsText.push_back( L'\n' );
				CSecureWString swsFormat = bStatic ? _DEC_WS_D71C01DC_Searches_only_static_memory__modules__every__u_bytes : _DEC_WS_3646A145_Searches_every__u_bytes__aligned_;
				std::swprintf( wszBuffer, std::size( wszBuffer ), swsFormat.c_str(), ui32PtrSize );
				swsText += wszBuffer;

				bool bCapped = false;
				ee::CExpEvalContainer::EE_RESULT rFrom, rTo;
				CComboBox * pcbFrom = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_FROM_COMBO ));
				CComboBox * pcbTo = static_cast<CComboBox *>(FindChild( CNewPointerSearchLayout::MX_NPSI_TO_COMBO ));
				if ( pcbFrom && pcbTo && pcbFrom->GetTextAsExpression( rFrom, ee::CObject::EE_TF_NONE ) && pcbTo->GetTextAsExpression( rTo, ee::CObject::EE_TF_NONE ) ) {
					rFrom = ee::CExpEvalContainer::ConvertResult( rFrom, ee::EE_NC_UNSIGNED );
					rTo = ee::CExpEvalContainer::ConvertResult( rTo, ee::EE_NC_UNSIGNED );
					std::wstring wsFrom, wsTo;
					CUtilities::ToHex( rFrom.u.ui64Val, wsFrom, 1 );
					CUtilities::ToHex( rTo.u.ui64Val, wsTo, 1 );
					swsFormat = _DEC_WS_19729486_from__s_to__s_;
					std::swprintf( wszBuffer, std::size( wszBuffer ), swsFormat.c_str(), wsFrom.c_str(), wsTo.c_str() );
					swsText.push_back( L' ' );
					swsText += wszBuffer;
					bCapped = true;
				}
				if ( !bCapped ) { swsText.push_back( L'.' ); }
			}
			::SecureZeroMemory( wszBuffer, sizeof( wszBuffer ) );

			pwTmp = FindChild( CNewPointerSearchLayout::MX_NPSI_DESC_LABEL );
			if ( pwTmp ) { pwTmp->SetTextW( swsText.c_str() ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the size of a pointer in the target process.
	 *
	 * \return Returns 4 for a 32-bit process or 8 for a 64-bit process.
	 **/
	uint32_t CNewPointerSearchWindow::PointerSize() const {
		if ( m_pmhMemHack && m_pmhMemHack->Process().ProcIsOpened() ) {
			return m_pmhMemHack->Process().Is32Bit() ? sizeof( uint32_t ) : sizeof( uint64_t );
		}
		return CSystem::Is32Bit() ? sizeof( uint32_t ) : sizeof( uint64_t );
	}

	/**
	 * Determines whether an address is allocated, accessible memory in the target process.
	 *
	 * \param _ui64Address The address to check.
	 * \return Returns true if a pointer to the address can be dereferenced.
	 **/
	bool CNewPointerSearchWindow::IsValidTarget( uint64_t _ui64Address ) const {
		if ( !m_pmhMemHack || !m_pmhMemHack->Process().ProcIsOpened() ) { return false; }
		if ( PointerSize() == sizeof( uint32_t ) && _ui64Address > UINT32_MAX ) { return false; }
		MEMORY_BASIC_INFORMATION64 mbiInfo = {};
		if ( !m_pmhMemHack->Process().VirtualQueryEx( _ui64Address, &mbiInfo ) ) { return false; }
		if ( _ui64Address < mbiInfo.BaseAddress || _ui64Address - mbiInfo.BaseAddress >= mbiInfo.RegionSize ) { return false; }
		return mbiInfo.State == MEM_COMMIT && mbiInfo.Protect != 0 && !(mbiInfo.Protect & (PAGE_NOACCESS | PAGE_GUARD));
	}

	/**
	 * Creates the Quick Expression that matches an evaluation type and its values.
	 *
	 * \param _sExpression Receives the expression.
	 * \param _lpEvalType The evaluation type.
	 * \param _ui64Low The target (or the low end of the range).
	 * \param _ui64High The high end of the range.
	 **/
	void CNewPointerSearchWindow::CreateExpression( CSecureString &_sExpression, LPARAM _lpEvalType, uint64_t _ui64Low, uint64_t _ui64High ) {
		_sExpression.clear();
		switch ( _lpEvalType ) {
			case CUtilities::MX_ET_EXACT : {
				_sExpression = _DEC_S_BA988A07_______;
				AppendHex( _sExpression, _ui64Low );
				break;
			}
			case CUtilities::MX_ET_NOT_EQUAL_TO : {
				_sExpression = _DEC_S_AFA4D013_______;
				AppendHex( _sExpression, _ui64Low );
				break;
			}
			case CUtilities::MX_ET_GREATER_THAN : {
				_sExpression = _DEC_S_0FFD4DE8______;
				AppendHex( _sExpression, _ui64Low );
				break;
			}
			case CUtilities::MX_ET_LESS_THAN : {
				_sExpression = _DEC_S_3DCB2F6A______;
				AppendHex( _sExpression, _ui64Low );
				break;
			}
			case CUtilities::MX_ET_RANGE : {
				_sExpression = _DEC_S_68223D78________;
				AppendHex( _sExpression, std::min( _ui64Low, _ui64High ) );
				_sExpression.append( _DEC_S_C4C57451_____________ );
				AppendHex( _sExpression, std::max( _ui64Low, _ui64High ) );
				_sExpression.push_back( ')' );
				break;
			}
			case CUtilities::MX_ET_UNKNOWN : {
				_sExpression = _DEC_S_AFA4D013_______;
				_sExpression.push_back( '0' );
				break;
			}
			default : {}
		}
	}

	/**
	 * Appends an address to a string as a hexadecimal number the expression evaluator reads (with a 0x prefix).
	 *
	 * \param _sString The string to which to append the address.
	 * \param _ui64Value The address.
	 **/
	void CNewPointerSearchWindow::AppendHex( CSecureString &_sString, uint64_t _ui64Value ) {
		CHAR szBuffer[32];
		CUtilities::ToHex( _ui64Value, szBuffer, std::size( szBuffer ), 1, false );
		_sString.push_back( '0' );
		_sString.push_back( 'x' );
		_sString.append( szBuffer );
	}

	/**
	 * The user-variable (??) handler used when verifying expressions.
	 *
	 * \param _uiptrData A pointer to the result to return.
	 * \param _peecContainer The expression container.
	 * \param _rResult Receives the value of ??.
	 * \return Returns true.
	 **/
	bool __stdcall CNewPointerSearchWindow::UserVarHandler( uintptr_t _uiptrData, ee::CExpEvalContainer *, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
		::memcpy( &_rResult, reinterpret_cast<const void *>(_uiptrData), sizeof( _rResult ) );
		return true;
	}

}	// namespace mx
