#include "MXAddFoundAddressWindow.h"
#include "../MainWindow/MXMhsMainWindow.h"
#include "../MemHack/MXWindowMemHack.h"

#include <ComboBox/LSWComboBox.h>
#include <EEExpEval.h>
#include <Tab/LSWTab.h>


namespace mx {

	CAddFoundAddressWindow::CAddFoundAddressWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout.AddStyle( WS_CLIPCHILDREN ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pmhMemHack( reinterpret_cast<CMemHack *>(_ui64Data) ) {
	}

	// == Functions.
	// WM_INITDIALOG.
	CWidget::LSW_HANDLED CAddFoundAddressWindow::InitDialog() {
		try {
			auto pwTmp = FindChild( Layout::MX_ADI_TYPE_COMBO );
			if ( pwTmp ) {
				LPARAM lpParm = m_pmhMemHack->Options().lpAddValLastType == LPARAM( -1 ) ? m_pmhMemHack->Searcher().LastSearchParms().dtLVal.dtType : m_pmhMemHack->Options().lpAddValLastType;
				if ( m_pmhMemHack->Searcher().LastSearchParms().stType == CUtilities::MX_ST_STRING_SEARCH ) {
					lpParm = CUtilities::MX_DT_STRING;
				}
				CUtilities::FillComboWithEditTypes( pwTmp, lpParm );
			}


			pwTmp = FindChild( Layout::MX_ADI_DESC_COMBO );
			if ( pwTmp ) {
				CUtilities::FillComboWithStrings( pwTmp, m_pmhMemHack->Options().vAddValDescriptionHistory, 0 );
			}
			pwTmp = FindChild( Layout::MX_ADI_ADDRESS_COMBO );
			if ( pwTmp ) {
				CUtilities::FillComboWithStrings( pwTmp, m_pmhMemHack->Options().vAddValAddrHistory, 0 );
			}
			pwTmp = FindChild( Layout::MX_ADI_CODEPAGE_COMBO );
			if ( pwTmp ) {
				CUtilities::FillComboBoxWithCodePages( pwTmp, m_pmhMemHack->Options().lpAddValLastCodePage );
			}
			FillRegions();

			Update();
		}
		catch ( ... ) {}

		return CParent::InitDialog();
	}

	// WM_COMMAND from control.
	CWidget::LSW_HANDLED CAddFoundAddressWindow::Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) {
		switch ( _wId ) {
			case Layout::MX_ADI_OK : {
				{
					CSecureWString swsStr;
					auto pwTmp = FindChild( Layout::MX_ADI_DESC_COMBO );
					if ( pwTmp ) {
						swsStr = pwTmp->GetTextW();
					}
					uint64_t ui64Address;
					pwTmp = FindChild( Layout::MX_ADI_ADDRESS_COMBO );
					if ( pwTmp ) {
						ee::CExpEvalContainer::EE_RESULT rRes;
						if ( !pwTmp->GetTextAsUInt64Expression( rRes ) ) {
							lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_55A026BA_Invalid_Address.c_str() );
							return LSW_H_HANDLED;
						}
						ui64Address = rRes.u.ui64Val;
					}

					CUtilities::MX_DATA_TYPES dtType = CUtilities::MX_DT_UINT32;
					pwTmp = FindChild( Layout::MX_ADI_TYPE_COMBO );
					if ( pwTmp ) {
						dtType = static_cast<CUtilities::MX_DATA_TYPES>(pwTmp->GetCurSelItemData());
					}
					try {
						auto famMan = m_pmhMemHack->FoundAddressManager();
						auto faAddress = famMan->AddFoundAddress( m_pmhMemHack );
						if ( faAddress ) {
							if ( dtType == CUtilities::MX_DT_STRING ) {
								UINT uiCodePage = CCodePages::GetSystemDefaultAnsiCodePage();
								pwTmp = FindChild( Layout::MX_ADI_CODEPAGE_COMBO );
								if ( pwTmp ) {
									uiCodePage = static_cast<UINT>(pwTmp->GetCurSelItemData());
									if MX_UNLIKELY( uiCodePage == static_cast<UINT>(-1) ) {
										uiCodePage = CCodePages::GetSystemDefaultAnsiCodePage();
									}
								}
							}
							else {
								size_t sOffset = 0;
								std::vector<uint8_t> vData( CUtilities::DataTypeSize( dtType ) );
								uint32_t ui32Region = CFoundAddress::MX_NO_REGION;
								uint64_t ui64ItemAddress = ui64Address;
								LPARAM lpRegion = -1;
								pwTmp = FindChild( Layout::MX_ADI_REGION_COMBO );
								if ( pwTmp && ::IsWindowEnabled( pwTmp->Wnd() ) ) { lpRegion = pwTmp->GetCurSelItemData(); }
								if ( lpRegion >= 0 && m_pmhMemHack->Process().IsEmulated() && uint64_t( lpRegion ) < m_pmhMemHack->Process().TotalMemoryRegions() ) {
									ui32Region = uint32_t( lpRegion );
									uint64_t ui64First = 0, ui64Last = 0;
									if ( m_pmhMemHack->Process().GetEmulatedMemoryRange( ui32Region, ui64First, ui64Last ) && (ui64Address < ui64First || ui64Address > ui64Last) ) {
										famMan->Delete( faAddress->Id() );
										CSecureWString swsMsg = _DEC_WS_34E63F6A_The_address_is_outside_of_the_region__;
										swsMsg += HexText( ui64First );
										swsMsg.push_back( wchar_t( 0x2013 ) );
										swsMsg += HexText( ui64Last );
										swsMsg += _DEC_WS_D94980DB___;
										lsw::CBase::MessageBoxError( Wnd(), swsMsg.c_str(), _DEC_WS_55A026BA_Invalid_Address.c_str() );
										return LSW_H_HANDLED;
									}
									uint64_t ui64Mapped = 0;
									if ( m_pmhMemHack->Process().AddressOf( ui32Region, ui64Address, ui64Mapped ) ) {
										m_pmhMemHack->ReadProcessMemory_PreProcessed( ui64Mapped, vData, CUtilities::DataTypeSize( dtType ), sOffset );
									}
									else {
										sOffset = 0;
										m_pmhMemHack->Process().ReadEmulatedMemory( ui32Region, ui64Address, vData.size(), vData.data() );
									}
									if ( sOffset > vData.size() ) { sOffset = 0; }
								}
								else {
									m_pmhMemHack->ReadProcessMemory_PreProcessed( ui64Address, vData, CUtilities::DataTypeSize( dtType ), sOffset );
									if ( !m_pmhMemHack->Process().LocateAddress( ui64Address, ui32Region, ui64ItemAddress ) ) {
										ui32Region = CFoundAddress::MX_NO_REGION;
										ui64ItemAddress = ui64Address;
									}
								}
								faAddress->SetRegion( ui32Region );
								if ( !faAddress->InitWithAddressAndDataType( ui64ItemAddress, dtType, vData.data() + sOffset ) ) {
									famMan->Delete( faAddress->Id() );
									lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_55A026BA_Invalid_Address.c_str() );
									return LSW_H_HANDLED;
								}
								faAddress->SetPreProcessing( m_pmhMemHack->Searcher().LastSearchParms().bsByteSwapping );
								
								auto ptlvTree = static_cast<CWindowMemHack *>(m_pmhMemHack)->Window()->MainTreeView();
								if ( ptlvTree ) {
									CUtilities::AddFoundAddressToTreeListView( ptlvTree, faAddress, &swsStr );
								}
							}
						}
						else {
							lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_F39F91A5_Out_of_memory_.c_str() );
							return LSW_H_HANDLED;
						}
					}
					catch ( ... ) {

					}
				}
				{
					MX_OPTIONS oOption = m_pmhMemHack->Options();
					auto pwTmp = FindChild( Layout::MX_ADI_DESC_COMBO );
					if ( pwTmp ) {
						CUtilities::AddOrMove<CSecureWString>( oOption.vAddValDescriptionHistory, pwTmp->GetTextW() );
					}
					pwTmp = FindChild( Layout::MX_ADI_ADDRESS_COMBO );
					if ( pwTmp ) {
						CUtilities::AddOrMove<CSecureWString>( oOption.vAddValAddrHistory, pwTmp->GetTextW() );
					}
					pwTmp = FindChild( Layout::MX_ADI_TYPE_COMBO );
					if ( pwTmp ) {
						oOption.lpAddValLastType = pwTmp->GetCurSelItemData();
					}
					pwTmp = FindChild( Layout::MX_ADI_CODEPAGE_COMBO );
					if ( pwTmp ) {
						oOption.lpAddValLastCodePage = pwTmp->GetCurSelItemData();
					}
					m_pmhMemHack->SetOptions( oOption );
				}
				::EndDialog( Wnd(), 1 );
				return LSW_H_HANDLED;
			}
			case Layout::MX_ADI_CANCEL : {
				return Close();
			}
			return LSW_H_CONTINUE;
		}
		Update();
		return CParent::Command( _wCtrlCode, _wId, _pwSrc );
	}

	// WM_CLOSE.
	CWidget::LSW_HANDLED CAddFoundAddressWindow::Close() {
		::EndDialog( Wnd(), 0 );
		return LSW_H_HANDLED;
	}

	/**
	 * Fills the Region combo box: the current view (addresses as MHS X shows them), then every region of the emulated memory
	 *	when Emulation View is on.
	 **/
	void CAddFoundAddressWindow::FillRegions() {
		auto pwCombo = FindChild( Layout::MX_ADI_REGION_COMBO );
		if ( !pwCombo || !pwCombo->IsComboBox() ) { return; }
		auto pcbCombo = static_cast<CComboBox *>(pwCombo);
		const bool bEmulated = m_pmhMemHack && m_pmhMemHack->Process().IsEmulated();
		INT iIndex = pcbCombo->AddString( bEmulated ? _DEC_WS_F2CFC130_Current_View.c_str() : _DEC_WS_F06977BE_Process_Memory.c_str() );
		pcbCombo->SetItemData( iIndex, LPARAM( -1 ) );
		if ( bEmulated ) {
			const CProcess & pProcess = m_pmhMemHack->Process();
			const uint32_t ui32Total = std::min<uint32_t>( pProcess.TotalMemoryRegions(), 4096 );
			for ( uint32_t I = 0; I < ui32Total; ++I ) {
				CSecureWString swsName = pProcess.GetEmulatedMemoryRegionName( I );
				if ( swsName.empty() ) {
					swsName = _DEC_WS_9FB84021_Region_;
					swsName += CSecureWString( std::to_wstring( I ).c_str() );
				}
				uint64_t ui64First = 0, ui64Last = 0;
				if ( pProcess.GetEmulatedMemoryRange( I, ui64First, ui64Last ) ) {
					swsName += _DEC_WS_E1E89EA7___;
					swsName += HexText( ui64First );
					swsName.push_back( wchar_t( 0x2013 ) );
					swsName += HexText( ui64Last );
					swsName.push_back( L')' );
				}
				iIndex = pcbCombo->AddString( swsName.c_str() );
				pcbCombo->SetItemData( iIndex, LPARAM( I ) );
			}
		}
		pcbCombo->SetCurSelByItemData( LPARAM( -1 ) );
		pcbCombo->AutoSetMinListWidth();
		pwCombo->SetEnabled( bEmulated );
		auto pwLabel = FindChild( Layout::MX_ADI_REGION_LABEL );
		if ( pwLabel ) { pwLabel->SetEnabled( bEmulated ); }
	}

	/**
	 * Formats a value as hexadecimal with a 0x prefix.
	 *
	 * \param _ui64Value The value.
	 * \return Returns the text.
	 **/
	CSecureWString CAddFoundAddressWindow::HexText( uint64_t _ui64Value ) {
		CSecureWString swsRet;
		swsRet.push_back( L'0' );
		swsRet.push_back( L'x' );
		int iShift = 60;
		while ( iShift > 0 && ((_ui64Value >> iShift) & 0xF) == 0 ) { iShift -= 4; }
		for ( ; iShift >= 0; iShift -= 4 ) {
			const uint32_t ui32Digit = uint32_t( (_ui64Value >> iShift) & 0xF );
			swsRet.push_back( wchar_t( ui32Digit < 10 ? L'0' + ui32Digit : L'A' + ui32Digit - 10 ) );
		}
		return swsRet;
	}

	// Updates the dialog after changing some parameters.
	void CAddFoundAddressWindow::Update() {
		CUtilities::MX_DATA_TYPES dtType = CUtilities::MX_DT_UINT32;
		auto pwTmp = FindChild( Layout::MX_ADI_TYPE_COMBO );
		if ( pwTmp ) {
			dtType = static_cast<CUtilities::MX_DATA_TYPES>(pwTmp->GetCurSelItemData());
		}


		pwTmp = FindChild( Layout::MX_ADI_CODEPAGE_LABEL );
		if ( pwTmp ) {
			pwTmp->SetEnabled( dtType == CUtilities::MX_DT_STRING );
		}
		pwTmp = FindChild( Layout::MX_ADI_CODEPAGE_COMBO );
		if ( pwTmp ) {
			pwTmp->SetEnabled( dtType == CUtilities::MX_DT_STRING );
		}
	}

}	// namespace mx
