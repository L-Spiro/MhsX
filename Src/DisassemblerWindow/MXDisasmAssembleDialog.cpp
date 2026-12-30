#include "MXDisasmAssembleDialog.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <algorithm>


namespace mx {

	CDisasmAssembleDialog::CDisasmAssembleDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pdData( reinterpret_cast<MX_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _dData The data.
	 * \return Returns true if at least one change was made.
	 **/
	bool CDisasmAssembleDialog::Show( CWidget * _pwParent, MX_DATA &_dData ) {
		_dData.ui32Changes = 0;
		if ( !_dData.pdvhHost ) { return false; }
		CDisasmAssembleLayout::CreateAssembleDialog( _pwParent, reinterpret_cast<uint64_t>(&_dData) );
		return _dData.ui32Changes != 0;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmAssembleDialog::InitDialog() {
		CParent::InitDialog();
		if ( !m_pdData || !m_pdData->pdvhHost ) { return LSW_H_HANDLED; }
		SetChecked( CDisasmAssembleLayout::MX_AI_MODE_ASM, !m_pdData->bBytes );
		SetChecked( CDisasmAssembleLayout::MX_AI_MODE_BYTES, m_pdData->bBytes );
		SetChecked( CDisasmAssembleLayout::MX_AI_FILL, m_pdData->bFill );
		SetChecked( CDisasmAssembleLayout::MX_AI_KEEP, m_pdData->bKeep );
		CWidget * pwText = FindChild( CDisasmAssembleLayout::MX_AI_TEXT );
		if ( pwText && pwText->Wnd() ) {
			::SendMessageW( pwText->Wnd(), CB_LIMITTEXT, 512, 0 );
			if ( m_pdData->pvHistory ) {
				for ( const auto & wsOld : (*m_pdData->pvHistory) ) { ::SendMessageW( pwText->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wsOld.c_str()) ); }
			}
		}
		const bool bAssembler = m_pdData->pdvhHost->DisasmDocument().CanAssemble();
		if ( !bAssembler ) {
			m_pdData->bBytes = true;
			SetChecked( CDisasmAssembleLayout::MX_AI_MODE_ASM, false );
			SetChecked( CDisasmAssembleLayout::MX_AI_MODE_BYTES, true );
			EnableControl( CDisasmAssembleLayout::MX_AI_MODE_ASM, false );
		}
		if ( !m_pdData->bBytes && pwText ) {
			try {
				const CDisasmDocument & ddDoc = m_pdData->pdvhHost->DisasmDocument();
				const size_t sLine = ddDoc.LineOf( m_pdData->ui64Address );
				CDisasmDocument::MX_LINE_TEXT ltText;
				if ( sLine != SIZE_MAX && ddDoc.Lines()[sLine].ui8Kind == CDisasmDocument::MX_LK_CODE && ddDoc.Lines()[sLine].ui64Address == m_pdData->ui64Address && ddDoc.LineText( sLine, ltText ) ) {
					std::wstring wsLine = ltText.wsMnemonic;
					if ( !ltText.wsOperands.empty() ) {
						wsLine.push_back( L' ' );
						wsLine += ltText.wsOperands;
					}
					pwText->SetTextW( wsLine.c_str() );
				}
			}
			catch ( ... ) {}
		}
		Describe();
		Preview( TypedText() );
		if ( pwText && pwText->Wnd() ) {
			::SendMessageW( pwText->Wnd(), CB_SETEDITSEL, 0, MAKELPARAM( 0, -1 ) );
			::SetFocus( pwText->Wnd() );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmAssembleDialog::Close() {
		if ( m_pdData ) {
			m_pdData->bFill = Checked( CDisasmAssembleLayout::MX_AI_FILL );
			m_pdData->bKeep = Checked( CDisasmAssembleLayout::MX_AI_KEEP );
		}
		::EndDialog( Wnd(), (m_pdData && m_pdData->ui32Changes) ? TRUE : FALSE );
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
	CWidget::LSW_HANDLED CDisasmAssembleDialog::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( !m_pdData ) { return LSW_H_HANDLED; }
		switch ( _wId ) {
			case CDisasmAssembleLayout::MX_AI_OK : {
				Apply();
				break;
			}
			case CDisasmAssembleLayout::MX_AI_CANCEL : { return Close(); }
			case CDisasmAssembleLayout::MX_AI_MODE_ASM : {}
			case CDisasmAssembleLayout::MX_AI_MODE_BYTES : {
				if ( _wCtrlCode == BN_CLICKED ) {
					m_pdData->bBytes = Checked( CDisasmAssembleLayout::MX_AI_MODE_BYTES );
					Describe();
					Preview( TypedText() );
				}
				break;
			}
			case CDisasmAssembleLayout::MX_AI_FILL : {
				if ( _wCtrlCode == BN_CLICKED ) { ShowChoice(); }
				break;
			}
			case CDisasmAssembleLayout::MX_AI_TEXT : {
				if ( _wCtrlCode == CBN_EDITCHANGE ) { Preview( TypedText() ); }
				else if ( _wCtrlCode == CBN_SELCHANGE ) {
					CWidget * pwText = FindChild( CDisasmAssembleLayout::MX_AI_TEXT );
					if ( pwText && pwText->Wnd() ) {
						const LRESULT lrSel = ::SendMessageW( pwText->Wnd(), CB_GETCURSEL, 0, 0 );
						if ( lrSel != CB_ERR ) {
							const LRESULT lrLen = ::SendMessageW( pwText->Wnd(), CB_GETLBTEXTLEN, WPARAM( lrSel ), 0 );
							if ( lrLen != CB_ERR && lrLen < 4096 ) {
								try {
									std::wstring wsSel( size_t( lrLen ) + 1, L'\0' );
									::SendMessageW( pwText->Wnd(), CB_GETLBTEXT, WPARAM( lrSel ), reinterpret_cast<LPARAM>(wsSel.data()) );
									wsSel.resize( size_t( lrLen ) );
									Preview( wsSel );
								}
								catch ( ... ) {}
							}
						}
					}
				}
				break;
			}
			case CDisasmAssembleLayout::MX_AI_ENCODINGS : {
				if ( _wCtrlCode == CBN_SELCHANGE ) { ShowChoice(); }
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
	CWidget::LSW_HANDLED CDisasmAssembleDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDOK : {
				Apply();
				return LSW_H_HANDLED;
			}
			case IDCANCEL : { return Close(); }
			default : { break; }
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Reads hexadecimal bytes (90 90, EB05, 0x90,0x90).
	 *
	 * \param _wsText The text.
	 * \param _vBytes Receives the bytes.
	 * \return Returns true if the text is only bytes and there is at least one.
	 **/
	bool CDisasmAssembleDialog::ParseBytes( const std::wstring &_wsText, std::vector<uint8_t> &_vBytes ) {
		_vBytes.clear();
		auto fHex = []( wchar_t _wcC ) -> int32_t {
			if ( _wcC >= L'0' && _wcC <= L'9' ) { return int32_t( _wcC - L'0' ); }
			if ( _wcC >= L'a' && _wcC <= L'f' ) { return int32_t( _wcC - L'a' + 10 ); }
			if ( _wcC >= L'A' && _wcC <= L'F' ) { return int32_t( _wcC - L'A' + 10 ); }
			return -1;
		};
		size_t sPos = 0;
		while ( sPos < _wsText.size() ) {
			const wchar_t wcC = _wsText[sPos];
			if ( wcC == L' ' || wcC == L'\t' || wcC == L',' || wcC == L';' ) {
				++sPos;
				continue;
			}
			if ( wcC == L'0' && sPos + 1 < _wsText.size() && (_wsText[sPos+1] == L'x' || _wsText[sPos+1] == L'X') ) {
				sPos += 2;
				continue;
			}
			size_t sEnd = sPos;
			while ( sEnd < _wsText.size() && fHex( _wsText[sEnd] ) >= 0 ) { ++sEnd; }
			if ( sEnd == sPos || ((sEnd - sPos) & 1) ) {
				_vBytes.clear();
				return false;
			}
			for ( size_t I = sPos; I < sEnd; I += 2 ) {
				if ( _vBytes.size() >= MX_AL_MAX_BYTES ) {
					_vBytes.clear();
					return false;
				}
				_vBytes.push_back( uint8_t( (fHex( _wsText[I] ) << 4) | fHex( _wsText[I+1] ) ) );
			}
			sPos = sEnd;
		}
		return !_vBytes.empty();
	}

	/**
	 * Gets text that explains an assembler error.
	 *
	 * \param _ui32Code The MX_DIS_ASM_ERRORS value.
	 * \return Returns the text.
	 **/
	CSecureWString CDisasmAssembleDialog::ErrorText( uint32_t _ui32Code ) {
		switch ( _ui32Code ) {
			case MX_DAE_SYNTAX : { return _DEC_WS_791FF213_This_cannot_be_read_as_an_instruction; }
			case MX_DAE_UNKNOWN_MNEMONIC : { return _DEC_WS_FE8FB341_Unknown_instruction; }
			case MX_DAE_BAD_OPERAND : { return _DEC_WS_D6C5093B_This_instruction_cannot_take_these_operands; }
			case MX_DAE_OPERAND_COUNT : { return _DEC_WS_A6E85AC0_This_instruction_takes_a_different_number_of_operands; }
			case MX_DAE_RANGE : { return _DEC_WS_BEA1F163_A_number_is_too_large_for_this_instruction; }
			case MX_DAE_TARGET_RANGE : { return _DEC_WS_FEBCEF57_The_destination_is_too_far_away_for_this_instruction; }
			case MX_DAE_SIZE_AMBIGUOUS : { return _DEC_WS_C8DCFBBA_The_size_of_the_memory_operand_is_not_known__write_byte_ptr__word_ptr__dword_ptr__or_the_like_; }
			case MX_DAE_SIZE_MISMATCH : { return _DEC_WS_6E5AF9A7_The_sizes_of_the_operands_do_not_match; }
			case MX_DAE_UNSUPPORTED : { return _DEC_WS_5BE18BE8_This_processor_has_no_assembler; }
			case MX_DAE_UNKNOWN_SYMBOL : { return _DEC_WS_CC554F7A_Unknown_name; }
			case MX_DAE_NOT_ACCEPTED : { return _DEC_WS_86AA87C3_This_is_an_undocumented_instruction__turn_on_Analyze_____Follow_Undocumented_Opcodes_to_use_it_; }
			case MX_DAE_NO_DESCRIPTOR : { return _DEC_WS_8CE9974B_The_shader_has_no_operand_descriptor_with_these_masks__swizzles__and_negations__add______desc_N____to_name_one_; }
			default : { return _DEC_WS_9D3A6BE4_The_instruction_could_not_be_assembled; }
		}
	}

	/**
	 * Shows where the change goes and what is there now.
	 **/
	void CDisasmAssembleDialog::Describe() {
		if ( !m_pdData || !m_pdData->pdvhHost ) { return; }
		try {
			const CDisasmDocument & ddDoc = m_pdData->pdvhHost->DisasmDocument();
			const uint64_t ui64Addr = m_pdData->ui64Address;
			std::wstring wsWhere = CSecureWString( _DEC_WS_FE24A2DF_At_ );
			wsWhere += ddDoc.AddressText( ui64Addr, false );
			const std::wstring wsName = ddDoc.AddressName( ui64Addr );
			if ( !wsName.empty() && wsName != ddDoc.AddressText( ui64Addr, false ) && wsName != ddDoc.AddressText( ui64Addr, true ) ) {
				wsWhere += CSecureWString( _DEC_WS_83B72ABB_____ );
				wsWhere += wsName;
			}
			const uint32_t ui32Func = ddDoc.Analysis().FunctionAt( ui64Addr );
			if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION && ui32Func < ddDoc.Analysis().Functions().size() ) {
				const uint64_t ui64Start = ddDoc.Analysis().Functions()[ui32Func].ui64Start;
				if ( ui64Start != ui64Addr ) {
					wsWhere += CSecureWString( _DEC_WS_8B32B429_____in_ );
					wsWhere += ddDoc.FunctionName( ui32Func );
					wsWhere.push_back( L'+' );
					CDisasmDocument::AppendHex( wsWhere, ui64Addr - ui64Start, 1 );
				}
			}
			SetControlText( CDisasmAssembleLayout::MX_AI_WHERE, wsWhere );
			std::wstring wsNow = CSecureWString( _DEC_WS_0DDD7604_Now__ );
			const size_t sLine = ddDoc.LineOf( ui64Addr );
			CDisasmDocument::MX_LINE_TEXT ltText;
			if ( sLine != SIZE_MAX && ddDoc.LineText( sLine, ltText ) && ddDoc.Lines()[sLine].ui8Kind != CDisasmDocument::MX_LK_GAP ) {
				const CDisasmDocument::MX_LINE & lLine = ddDoc.Lines()[sLine];
				wsNow += ltText.wsMnemonic;
				if ( !ltText.wsOperands.empty() ) {
					wsNow.push_back( L' ' );
					wsNow += ltText.wsOperands;
				}
				wsNow += CSecureWString( _DEC_WS_83B72ABB_____ );
				const size_t sBytes = size_t( std::min<uint64_t>( lLine.ui64Size, 16 ) );
				std::vector<uint8_t> vCur( sBytes );
				if ( sBytes && ddDoc.Source() && ddDoc.Source()->Read( ddDoc.SpaceIndex(), lLine.ui64Address, vCur.data(), sBytes ) == sBytes ) {
					wsNow += HexBytes( vCur.data(), sBytes );
					if ( lLine.ui64Size > sBytes ) { wsNow += std::wstring( 1, wchar_t( 0x2026 ) ); }
				}
				if ( lLine.ui64Address != ui64Addr ) { wsNow += CSecureWString( _DEC_WS_AA4D11E3___the_address_is_inside_this_line_ ); }
				if ( ddDoc.Patched( lLine.ui64Address, size_t( std::min<uint64_t>( lLine.ui64Size, 64 ) ) ) ) { wsNow += CSecureWString( _DEC_WS_BC666F36_____already_changed ); }
			}
			else { wsNow += CSecureWString( _DEC_WS_8520C3B8_nothing_can_be_read_here ); }
			SetControlText( CDisasmAssembleLayout::MX_AI_CURRENT, wsNow );
			CSecureWString swsHelp;
			if ( m_pdData->bBytes ) { swsHelp = _DEC_WS_0D84E782_Type_hexadecimal_bytes__such_as_90_90_or_EB05_; }
			else {
				const uint32_t ui32Arch = ddDoc.Arch() ? ddDoc.Arch()->Architecture() : uint32_t( MX_DA_UNKNOWN );
				if ( ui32Arch == MX_DA_6502 || ui32Arch == MX_DA_2A03 ) {
					swsHelp = _DEC_WS_F3E01FDE_Numbers_are_decimal__write___before_hexadecimal_and___before_binary_____is_this_address____and___take_the_low_and_high_bytes__and_names_can_be_used_;
				}
				else if ( ui32Arch == MX_DA_MIPS_I || ui32Arch == MX_DA_R5900 ) {
					swsHelp = _DEC_WS_0FAEC1FA_Numbers_are_decimal__write_0x_before_hexadecimal_and___before_binary_____is_this_address__and_names_can_be_used___Registers_take_ABI_names__a0__sp__or_numbers___4___li__la__move__b__and_the_like_expand_as_needed_;
				}
				else if ( ui32Arch == MX_DA_ARM_A32 || ui32Arch == MX_DA_ARM_T16 ) {
					swsHelp = _DEC_WS_6A9A8DEE_Numbers_are_decimal__write_0x_before_hexadecimal_and___before_binary____before_immediates_is_optional____Conditions_and_S_follow_the_mnemonic__addeqs__movne_____is_this_address__and_names_can_be_used___Code_in_Thumb_state_is_assembled_as_Thumb_;
				}
				else if ( ui32Arch == MX_DA_PICA200 ) {
					swsHelp = _DEC_WS_545C5DCE_Write_instructions_as_picasso_does__mad_r0__v0__c1_xxyz___r1_or_ifc_cmp_x_____cmp_y__else__end____The_shader___s_operand_descriptors_are_searched_for_the_masks_and_swizzles__add______desc_N____to_name_one___Addresses_count_bytes__4_per_instruction__;
				}
				else if ( ui32Arch == MX_DA_PS2_VU ) {
					swsHelp = _DEC_WS_8F01F9D4_Write_the_upper_and_lower_instructions_on_one_line__split_by____one_alone_is_paired_with_a_nop___add__e____m____d___or__t__for_the_flag_bits___Numbers_are_decimal__write_0x_before_hexadecimal_;
				}
				else {
					swsHelp = _DEC_WS_889AD5D6_Numbers_are_hexadecimal__write___before_decimal__or___after_it______is_this_address__and_names_of_functions_and_labels_can_be_used_;
				}
			}
			SetControlText( CDisasmAssembleLayout::MX_AI_HELP, swsHelp );
			EnableControl( CDisasmAssembleLayout::MX_AI_ENCODINGS, !m_pdData->bBytes );
			EnableControl( CDisasmAssembleLayout::MX_AI_ENCODING_LABEL, !m_pdData->bBytes );
		}
		catch ( ... ) {}
	}

	/**
	 * Assembles (or reads the bytes of) what was typed and lists the encodings.
	 *
	 * \param _wsText What was typed.
	 **/
	void CDisasmAssembleDialog::Preview( const std::wstring &_wsText ) {
		m_vModels.clear();
		m_vBytes.clear();
		m_wsText.clear();
		m_bValid = false;
		CWidget * pwEnc = FindChild( CDisasmAssembleLayout::MX_AI_ENCODINGS );
		if ( pwEnc && pwEnc->Wnd() ) { ::SendMessageW( pwEnc->Wnd(), CB_RESETCONTENT, 0, 0 ); }
		SetControlText( CDisasmAssembleLayout::MX_AI_WARNING, std::wstring() );
		if ( !m_pdData || !m_pdData->pdvhHost ) { return; }
		try {
			size_t sFirst = 0;
			while ( sFirst < _wsText.size() && (_wsText[sFirst] == L' ' || _wsText[sFirst] == L'\t') ) { ++sFirst; }
			size_t sLast = _wsText.size();
			while ( sLast > sFirst && (_wsText[sLast-1] == L' ' || _wsText[sLast-1] == L'\t') ) { --sLast; }
			const std::wstring wsTrimmed = _wsText.substr( sFirst, sLast - sFirst );
			if ( wsTrimmed.empty() ) {
				SetControlText( CDisasmAssembleLayout::MX_AI_RESULT, std::wstring() );
				EnableControl( CDisasmAssembleLayout::MX_AI_OK, false );
				return;
			}
			const CDisasmDocument & ddDoc = m_pdData->pdvhHost->DisasmDocument();
			if ( m_pdData->bBytes ) {
				std::vector<uint8_t> vBytes;
				if ( !ParseBytes( wsTrimmed, vBytes ) ) {
					SetControlText( CDisasmAssembleLayout::MX_AI_RESULT, CSecureWString( _DEC_WS_753753AC_These_are_not_hexadecimal_bytes__two_digits_each__ ) );
					EnableControl( CDisasmAssembleLayout::MX_AI_OK, false );
					return;
				}
				MX_DIS_ASM_MODEL damModel;
				const size_t sCopy = std::min<size_t>( vBytes.size(), MX_DL_MAX_BYTES );
				std::copy( vBytes.begin(), vBytes.begin() + sCopy, damModel.ui8Code );
				damModel.ui8Size = uint8_t( sCopy );
				m_vModels.push_back( damModel );
				m_vBytes = vBytes;
				m_wsText = CSecureWString( _DEC_WS_92ADBC87_Bytes_ );
				m_wsText += HexBytes( vBytes.data(), vBytes.size() );
				ShowChoice();
				return;
			}
			MX_DIS_ASM_ERROR daeError;
			if ( !ddDoc.Assemble( wsTrimmed, m_pdData->ui64Address, m_vModels, daeError ) || m_vModels.empty() ) {
				m_vModels.clear();
				std::wstring wsError = ErrorText( daeError.ui32Code );
				const size_t sCol = daeError.ui32Column;
				if ( daeError.ui32Length && sFirst + sCol < _wsText.size() && daeError.ui32Code != MX_DAE_UNSUPPORTED ) {
					const std::wstring wsPart = _wsText.substr( sFirst + sCol, std::min<size_t>( daeError.ui32Length, 64 ) );
					if ( !wsPart.empty() ) {
						wsError += CSecureWString( _DEC_WS_E5DDBBEE______ );
						wsError += wsPart;
						wsError.push_back( wchar_t( 0x201D ) );
					}
				}
				wsError.push_back( L'.' );
				SetControlText( CDisasmAssembleLayout::MX_AI_RESULT, wsError );
				EnableControl( CDisasmAssembleLayout::MX_AI_OK, false );
				return;
			}
			m_wsText = wsTrimmed;
			if ( pwEnc && pwEnc->Wnd() ) {
				for ( const auto & damModel : m_vModels ) {
					std::wstring wsItem = HexBytes( damModel.ui8Code, damModel.ui8Size );
					wsItem += CSecureWString( _DEC_WS_83B72ABB_____ );
					wsItem += std::to_wstring( damModel.ui8Size );
					wsItem += damModel.ui8Size == 1 ? CSecureWString( _DEC_WS_BB679D6B__byte ) : CSecureWString( _DEC_WS_C1D51046__bytes );
					if ( damModel.ui32Flags & MX_DAF_RELATIVE ) { wsItem += (damModel.ui32Flags & MX_DAF_SHORT) ? CSecureWString( _DEC_WS_BF0E082A___short_jump ) : CSecureWString( _DEC_WS_88EB4650___near_jump ); }
					else if ( damModel.ui8ConstantSize ) {
						wsItem += CSecureWString( _DEC_WS_43865999___ );
						wsItem += std::to_wstring( damModel.ui8ConstantSize );
						wsItem += CSecureWString( _DEC_WS_29E5C363__byte_constant );
					}
					if ( damModel.ui32Flags & MX_DAF_NONSTANDARD ) { wsItem += CSecureWString( _DEC_WS_BF11BC10___undocumented ); }
					if ( damModel.ui32Flags & MX_DAF_PREFERRED ) { wsItem += CSecureWString( _DEC_WS_10E8B09B___preferred_ ); }
					::SendMessageW( pwEnc->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wsItem.c_str()) );
				}
				::SendMessageW( pwEnc->Wnd(), CB_SETCURSEL, 0, 0 );
			}
			ShowChoice();
		}
		catch ( ... ) {
			m_vModels.clear();
			m_bValid = false;
			EnableControl( CDisasmAssembleLayout::MX_AI_OK, false );
		}
	}

	/**
	 * Works out the bytes of the chosen encoding, what they replace, and any warnings.
	 **/
	void CDisasmAssembleDialog::ShowChoice() {
		m_bValid = false;
		if ( !m_pdData || !m_pdData->pdvhHost || m_vModels.empty() ) {
			EnableControl( CDisasmAssembleLayout::MX_AI_OK, false );
			return;
		}
		try {
			const CDisasmDocument & ddDoc = m_pdData->pdvhHost->DisasmDocument();
			const uint64_t ui64Addr = m_pdData->ui64Address;
			size_t sChoice = 0;
			CWidget * pwEnc = FindChild( CDisasmAssembleLayout::MX_AI_ENCODINGS );
			if ( !m_pdData->bBytes && pwEnc && pwEnc->Wnd() ) {
				const LRESULT lrSel = ::SendMessageW( pwEnc->Wnd(), CB_GETCURSEL, 0, 0 );
				if ( lrSel != CB_ERR && size_t( lrSel ) < m_vModels.size() ) { sChoice = size_t( lrSel ); }
			}
			std::vector<uint8_t> vCode;
			if ( m_pdData->bBytes ) {
				ParseBytes( TypedText(), vCode );
				if ( vCode.empty() ) { vCode.assign( m_vModels[0].ui8Code, m_vModels[0].ui8Code + m_vModels[0].ui8Size ); }
			}
			else { vCode.assign( m_vModels[sChoice].ui8Code, m_vModels[sChoice].ui8Code + m_vModels[sChoice].ui8Size ); }
			uint64_t ui64Covered = 0;
			size_t sReplaced = 0;
			size_t sLine = ddDoc.LineOf( ui64Addr );
			const auto & vLines = ddDoc.Lines();
			while ( sLine != SIZE_MAX && sLine < vLines.size() && ui64Covered < vCode.size() && sReplaced < 64 ) {
				const CDisasmDocument::MX_LINE & lLine = vLines[sLine];
				if ( lLine.ui8Kind == CDisasmDocument::MX_LK_GAP ) { break; }
				if ( lLine.ui64Size ) {
					const uint64_t ui64End = lLine.ui64Address + lLine.ui64Size;
					if ( ui64End > ui64Addr + ui64Covered ) {
						ui64Covered = ui64End - ui64Addr;
						++sReplaced;
					}
				}
				++sLine;
			}
			if ( ui64Covered < vCode.size() ) { ui64Covered = vCode.size(); }
			const size_t sFill = (Checked( CDisasmAssembleLayout::MX_AI_FILL ) && ui64Covered > vCode.size() && ui64Covered - vCode.size() <= 64) ? size_t( ui64Covered - vCode.size() ) : 0;
			std::vector<uint8_t> vFill;
			if ( sFill && !ddDoc.Filler( ui64Addr + vCode.size(), sFill, vFill ) ) { vFill.clear(); }
			m_vBytes = vCode;
			m_vBytes.insert( m_vBytes.end(), vFill.begin(), vFill.end() );
			std::wstring wsResult = HexBytes( vCode.data(), vCode.size() );
			wsResult.push_back( L'\r' );
			wsResult.push_back( L'\n' );
			wsResult += std::to_wstring( vCode.size() );
			wsResult += vCode.size() == 1 ? CSecureWString( _DEC_WS_BB679D6B__byte ) : CSecureWString( _DEC_WS_C1D51046__bytes );
			if ( !vFill.empty() ) {
				wsResult += CSecureWString( _DEC_WS_FCCF203E__and_ );
				wsResult += std::to_wstring( vFill.size() );
				wsResult += vFill.size() == 1 ? CSecureWString( _DEC_WS_FC0477A7__byte_of_NOPs ) : CSecureWString( _DEC_WS_93D6C102__bytes_of_NOPs );
			}
			if ( sReplaced ) {
				wsResult += CSecureWString( _DEC_WS_13B448C3___in_place_of_ );
				wsResult += std::to_wstring( sReplaced );
				wsResult += sReplaced == 1 ? CSecureWString( _DEC_WS_8C11395C__line__ ) : CSecureWString( _DEC_WS_23C55170__lines__ );
				wsResult += std::to_wstring( ui64Covered );
				wsResult += ui64Covered == 1 ? CSecureWString( _DEC_WS_4A6BA8AC__byte_ ) : CSecureWString( _DEC_WS_0FCE4654__bytes_ );
			}
			std::vector<uint8_t> vNow( m_vBytes.size() );
			const bool bSame = ddDoc.Source() && ddDoc.Source()->Read( ddDoc.SpaceIndex(), ui64Addr, vNow.data(), vNow.size() ) == vNow.size() && vNow == m_vBytes;
			if ( bSame ) { wsResult += CSecureWString( _DEC_WS_9036A0F3_____these_bytes_are_already_there ); }
			wsResult.push_back( L'.' );
			SetControlText( CDisasmAssembleLayout::MX_AI_RESULT, wsResult );
			std::wstring wsWarn;
			auto fWarn = [&]( const std::wstring &_wsText ) {
				if ( !wsWarn.empty() ) { wsWarn.push_back( L' ' ); }
				wsWarn += _wsText;
			};
			const bool bPatchable = ddDoc.CanPatch( ui64Addr, m_vBytes.size() );
			if ( !bPatchable ) { fWarn( CSecureWString( _DEC_WS_8428546E_These_bytes_cannot_be_changed__they_are_not_part_of_the_file__or_the_memory_cannot_be_written_ ) ); }
			if ( bPatchable && ddDoc.Relocated( ui64Addr, m_vBytes.size() ) ) { fWarn( CSecureWString( _DEC_WS_994A7724_The_loader_relocates_some_of_these_bytes__so_they_change_if_the_file_is_loaded_at_another_address_ ) ); }
			for ( uint64_t I = 1; I < m_vBytes.size(); ++I ) {
				const uint32_t ui32Func = ddDoc.Analysis().FunctionStartingAt( ui64Addr + I );
				if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ) {
					std::wstring wsFunc = CSecureWString( _DEC_WS_1AB018E8_This_overwrites_the_start_of_ );
					wsFunc += ddDoc.FunctionName( ui32Func );
					wsFunc.push_back( L'.' );
					fWarn( wsFunc );
					break;
				}
			}
			if ( !sFill && ui64Covered > m_vBytes.size() ) { fWarn( CSecureWString( _DEC_WS_EFBB2D53_The_rest_of_the_last_line_replaced_is_left_as_it_is__check_Fill_to_turn_it_into_NOPs_ ) ); }
			SetControlText( CDisasmAssembleLayout::MX_AI_WARNING, wsWarn );
			m_bValid = bPatchable && !m_vBytes.empty() && !bSame;
			EnableControl( CDisasmAssembleLayout::MX_AI_OK, m_bValid );
		}
		catch ( ... ) {
			m_bValid = false;
			EnableControl( CDisasmAssembleLayout::MX_AI_OK, false );
		}
	}

	/**
	 * Writes the bytes.
	 **/
	void CDisasmAssembleDialog::Apply() {
		if ( !m_pdData || !m_pdData->pdvhHost ) { return; }
		if ( !m_bValid || m_vBytes.empty() ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		try {
			const std::wstring wsTyped = TypedText();
			const uint32_t ui32Ret = m_pdData->pdvhHost->ApplyPatch( m_pdData->ui64Address, m_vBytes, CSecureWString( m_wsText ) );
			if ( ui32Ret != CDisasmDocument::MX_PR_OK && ui32Ret != CDisasmDocument::MX_PR_NOTHING ) {
				CSecureWString swsError;
				switch ( ui32Ret ) {
					case CDisasmDocument::MX_PR_WRITE_FAILED : { swsError = _DEC_WS_0033EFEC_Only_part_of_the_bytes_could_be_written__the_part_that_was_written_is_in_the_list_of_changes_; break; }
					case CDisasmDocument::MX_PR_TOO_MANY : { swsError = _DEC_WS_69E509F0_The_list_of_changes_is_full_; break; }
					default : { swsError = _DEC_WS_F14C5BB4_These_bytes_cannot_be_changed_; }
				}
				lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_F77ED112_Assemble ).c_str() );
				if ( ui32Ret != CDisasmDocument::MX_PR_WRITE_FAILED ) { return; }
			}
			++m_pdData->ui32Changes;
			if ( m_pdData->pvHistory && !wsTyped.empty() ) {
				auto & vHist = (*m_pdData->pvHistory);
				vHist.erase( std::remove( vHist.begin(), vHist.end(), wsTyped ), vHist.end() );
				vHist.insert( vHist.begin(), wsTyped );
				if ( vHist.size() > MX_AL_HISTORY ) { vHist.resize( MX_AL_HISTORY ); }
			}
			m_pdData->bFill = Checked( CDisasmAssembleLayout::MX_AI_FILL );
			m_pdData->bKeep = Checked( CDisasmAssembleLayout::MX_AI_KEEP );
			if ( !m_pdData->bKeep ) {
				::EndDialog( Wnd(), TRUE );
				return;
			}
			m_pdData->ui64Address += m_vBytes.size();
			CWidget * pwText = FindChild( CDisasmAssembleLayout::MX_AI_TEXT );
			if ( pwText && pwText->Wnd() ) {
				::SendMessageW( pwText->Wnd(), CB_INSERTSTRING, 0, reinterpret_cast<LPARAM>(wsTyped.c_str()) );
				::SendMessageW( pwText->Wnd(), CB_SETEDITSEL, 0, MAKELPARAM( 0, -1 ) );
				::SetFocus( pwText->Wnd() );
			}
			Describe();
			Preview( TypedText() );
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the text of the edit box.
	 *
	 * \return Returns the text.
	 **/
	std::wstring CDisasmAssembleDialog::TypedText() {
		try {
			CWidget * pwText = FindChild( CDisasmAssembleLayout::MX_AI_TEXT );
			return pwText ? pwText->GetTextW() : std::wstring();
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Sets the text of a control.
	 *
	 * \param _wId The control.
	 * \param _wsText The text.
	 **/
	void CDisasmAssembleDialog::SetControlText( WORD _wId, const std::wstring &_wsText ) {
		CWidget * pwControl = FindChild( _wId );
		if ( pwControl ) { pwControl->SetTextW( _wsText.c_str() ); }
	}

	/**
	 * Determines whether a check box or radio button is checked.
	 *
	 * \param _wId The control.
	 * \return Returns true if it is checked.
	 **/
	bool CDisasmAssembleDialog::Checked( WORD _wId ) {
		CWidget * pwControl = FindChild( _wId );
		return pwControl && pwControl->Wnd() && ::SendMessageW( pwControl->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
	}

	/**
	 * Checks or clears a check box or radio button.
	 *
	 * \param _wId The control.
	 * \param _bCheck True to check it.
	 **/
	void CDisasmAssembleDialog::SetChecked( WORD _wId, bool _bCheck ) {
		CWidget * pwControl = FindChild( _wId );
		if ( pwControl && pwControl->Wnd() ) { ::SendMessageW( pwControl->Wnd(), BM_SETCHECK, _bCheck ? BST_CHECKED : BST_UNCHECKED, 0 ); }
	}

	/**
	 * Enables or disables a control.
	 *
	 * \param _wId The control.
	 * \param _bEnable True to enable it.
	 **/
	void CDisasmAssembleDialog::EnableControl( WORD _wId, bool _bEnable ) {
		CWidget * pwControl = FindChild( _wId );
		if ( pwControl && pwControl->Wnd() ) { ::EnableWindow( pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
	}

	/**
	 * Formats bytes as hexadecimal pairs separated by spaces.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmAssembleDialog::HexBytes( const uint8_t * _pui8Bytes, size_t _sSize ) {
		std::wstring wsRet;
		for ( size_t I = 0; I < _sSize; ++I ) {
			if ( I ) { wsRet.push_back( L' ' ); }
			const uint8_t ui8Hi = _pui8Bytes[I] >> 4, ui8Lo = _pui8Bytes[I] & 0xF;
			wsRet.push_back( wchar_t( ui8Hi < 10 ? L'0' + ui8Hi : L'A' + ui8Hi - 10 ) );
			wsRet.push_back( wchar_t( ui8Lo < 10 ? L'0' + ui8Lo : L'A' + ui8Lo - 10 ) );
		}
		return wsRet;
	}

}	// namespace mx
