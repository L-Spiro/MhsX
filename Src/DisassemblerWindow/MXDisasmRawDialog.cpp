#include "MXDisasmRawDialog.h"
#include "../Disassembler/MXDisasmArm.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <cwctype>


namespace mx {

	namespace {

		/** An instruction set offered. */
		struct MX_ISA_CHOICE {
			uint32_t												ui32Architecture;	/**< The MX_DIS_ARCHITECTURE. */
			uint32_t												ui32Model;			/**< The CPU model. */
			uint32_t												ui32Mode;			/**< The MX_DIS_MODE of the entry point. */
		};

		/** The instruction sets offered, in the order of the combo box. */
		const MX_ISA_CHOICE g_icArchitectures[] = {
			{ MX_DA_6502, 0, 0 }, { MX_DA_2A03, 0, 0 }, { MX_DA_X86_16, 0, 0 }, { MX_DA_X86_32, 0, 0 }, { MX_DA_X86_64, 0, 0 }, { MX_DA_MIPS_I, 0, 0 },
			{ MX_DA_R5900, 0, 0 }, { MX_DA_PS2_VU, 0, 0 },
			{ MX_DA_ARM_A32, CDisasmArm::MX_AM_ARMV6K, 0 }, { MX_DA_ARM_A32, CDisasmArm::MX_AM_ARMV6K, MX_DM_THUMB }, { MX_DA_ARM_A32, CDisasmArm::MX_AM_ARMV5TE, 0 },
			{ MX_DA_ARM_A32, CDisasmArm::MX_AM_ARMV5TE, MX_DM_THUMB }, { MX_DA_ARM_A32, CDisasmArm::MX_AM_ARMV4T, 0 }, { MX_DA_ARM_A32, CDisasmArm::MX_AM_ARMV4T, MX_DM_THUMB },
			{ MX_DA_PICA200, 0, 0 },
		};

		/** The choice used when nothing else fits (x86-64). */
		constexpr size_t g_sDefaultChoice = 4;

	}	// namespace

	CDisasmRawDialog::CDisasmRawDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pdData( reinterpret_cast<MX_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Shows the dialog.
	 *
	 * \param _pwParent The parent window.
	 * \param _swsName The name of the file.
	 * \param _ui64FileSize The size of the file.
	 * \param _oOptions The options to edit; changed only if the user clicks OK.
	 * \return Returns true if the user clicked OK.
	 **/
	bool CDisasmRawDialog::Show( CWidget * _pwParent, const CSecureWString &_swsName, uint64_t _ui64FileSize, CDisasmRawSource::MX_OPTIONS &_oOptions ) {
		CDisasmRawSource::MX_OPTIONS oCopy = _oOptions;
		MX_DATA dData;
		dData.poOptions = &oCopy;
		dData.ui64FileSize = _ui64FileSize;
		dData.swsName = _swsName;
		if ( !CDisasmRawLayout::CreateRawDialog( _pwParent, reinterpret_cast<uint64_t>(&dData) ) ) { return false; }
		_oOptions = oCopy;
		return true;
	}

	/**
	 * Suggests options for a file: a DOS .COM file at 100h in 16-bit code, the .code of a 3DS program (code.bin) as ARM11 code at
	 *	00100000h, a Game Boy Advance ROM as ARM7TDMI code at 08000000h, a .vu, .vu0, or .vu1 file of 16 KiB or less as Vector Unit
	 *	microcode at 0, a file of 64 KiB or less as 6502 code ending at FFFFh (so that its vectors are where the CPU reads them), and
	 *	anything else as x86-64 code at 0.
	 *
	 * \param _swsName The name of the file.
	 * \param _ui64FileSize The size of the file.
	 * \param _oOptions Receives the options.
	 **/
	void CDisasmRawDialog::Suggest( const CSecureWString &_swsName, uint64_t _ui64FileSize, CDisasmRawSource::MX_OPTIONS &_oOptions ) {
		_oOptions = CDisasmRawSource::MX_OPTIONS();
		std::wstring wsExt;
		const size_t sDot = _swsName.rfind( L'.' );
		if ( sDot != CSecureWString::npos ) {
			for ( size_t I = sDot + 1; I < _swsName.size(); ++I ) { wsExt.push_back( wchar_t( std::towlower( _swsName[I] ) ) ); }
		}
		const std::wstring wsCom( CSecureWString( _DEC_WS_64B6C6E6_com ).c_str() );
		const std::wstring wsVu( CSecureWString( _DEC_WS_18D3493C_vu ).c_str() );
		const std::wstring wsCode( CSecureWString( _DEC_WS_77153098_code ).c_str() );
		const std::wstring wsCodeBin( CSecureWString( _DEC_WS_9184AABE_code_bin ).c_str() );
		const std::wstring wsGba( CSecureWString( _DEC_WS_DFA75C5C_gba ).c_str() );
		std::wstring wsLowerName;
		for ( wchar_t wcC : _swsName ) { wsLowerName.push_back( wchar_t( std::towlower( wcC ) ) ); }
		const bool bCtrCode = wsExt == wsCode || (wsLowerName.size() >= wsCodeBin.size() && wsLowerName.compare( wsLowerName.size() - wsCodeBin.size(), wsCodeBin.size(), wsCodeBin ) == 0);
		const bool bVu = wsExt == wsVu || (wsExt.size() == 3 && wsExt.compare( 0, 2, wsVu ) == 0 && (wsExt[2] == L'0' || wsExt[2] == L'1'));
		if ( wsExt == wsCom && _ui64FileSize <= 0xFF00 ) {
			_oOptions.ui32Architecture = MX_DA_X86_16;
			_oOptions.ui64Base = 0x100;
		}
		else if ( bCtrCode && _ui64FileSize && _ui64FileSize <= 0x10000000 ) {
			_oOptions.ui32Architecture = MX_DA_ARM_A32;
			_oOptions.ui32Model = CDisasmArm::MX_AM_ARMV6K;
			_oOptions.ui64Base = 0x00100000;
		}
		else if ( wsExt == wsGba && _ui64FileSize && _ui64FileSize <= 0x02000000 ) {
			_oOptions.ui32Architecture = MX_DA_ARM_A32;
			_oOptions.ui32Model = CDisasmArm::MX_AM_ARMV4T;
			_oOptions.ui64Base = 0x08000000;
		}
		else if ( bVu && _ui64FileSize && _ui64FileSize <= 0x4000 ) {
			_oOptions.ui32Architecture = MX_DA_PS2_VU;
			_oOptions.ui64Base = 0;
		}
		else if ( _ui64FileSize && _ui64FileSize <= 0x10000 ) {
			_oOptions.ui32Architecture = MX_DA_6502;
			_oOptions.ui64Base = 0x10000ULL - _ui64FileSize;
		}
		else {
			_oOptions.ui32Architecture = MX_DA_X86_64;
			_oOptions.ui64Base = 0;
		}
	}

	/**
	 * Parses a hexadecimal number (an optional 0x, $, or h, and spaces, are allowed).
	 *
	 * \param _wsText The text.
	 * \param _ui64Value Receives the value.
	 * \return Returns false if the text is not a hexadecimal number that fits in 64 bits.
	 **/
	bool CDisasmRawDialog::ParseHex( const std::wstring &_wsText, uint64_t &_ui64Value ) {
		_ui64Value = 0;
		std::wstring wsDigits;
		for ( wchar_t wcC : _wsText ) {
			if ( wcC == L' ' || wcC == L'\t' || wcC == L'_' || wcC == L'\'' ) { continue; }
			wsDigits.push_back( wchar_t( std::towlower( wcC ) ) );
		}
		if ( wsDigits.size() > 2 && wsDigits[0] == L'0' && wsDigits[1] == L'x' ) { wsDigits.erase( 0, 2 ); }
		else if ( !wsDigits.empty() && wsDigits[0] == L'$' ) { wsDigits.erase( 0, 1 ); }
		else if ( wsDigits.size() > 1 && wsDigits.back() == L'h' ) { wsDigits.pop_back(); }
		if ( wsDigits.empty() || wsDigits.size() > 16 ) { return false; }
		for ( wchar_t wcC : wsDigits ) {
			uint64_t ui64D;
			if ( wcC >= L'0' && wcC <= L'9' ) { ui64D = uint64_t( wcC - L'0' ); }
			else if ( wcC >= L'a' && wcC <= L'f' ) { ui64D = uint64_t( wcC - L'a' + 10 ); }
			else { return false; }
			_ui64Value = (_ui64Value << 4) | ui64D;
		}
		return true;
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmRawDialog::InitDialog() {
		if ( m_pdData && m_pdData->poOptions ) {
			const CDisasmRawSource::MX_OPTIONS & oOpt = (*m_pdData->poOptions);
			CWidget * pwFile = FindChild( CDisasmRawLayout::MX_RBI_FILE );
			if ( pwFile ) {
				std::wstring wsFile( m_pdData->swsName.c_str() );
				wsFile.push_back( L' ' );
				wsFile.push_back( wchar_t( 0x00B7 ) );
				wsFile.push_back( L' ' );
				std::wstring wsSize = std::to_wstring( m_pdData->ui64FileSize );
				for ( size_t I = wsSize.size(); I > 3; I -= 3 ) { wsSize.insert( I - 3, 1, L',' ); }
				wsFile += wsSize;
				wsFile += CSecureWString( _DEC_WS_C1D51046__bytes ).c_str();
				pwFile->SetTextW( wsFile.c_str() );
			}
			CWidget * pwIsa = FindChild( CDisasmRawLayout::MX_RBI_ISA );
			if ( pwIsa ) {
				const CSecureWString swsNames[std::size( g_icArchitectures )] = { _DEC_WS_77033CE4_MOS_6502__Commodore_64__Apple_II__Atari_, _DEC_WS_E285A9C8_Ricoh_2A03__NES__Famicom_,
					_DEC_WS_EB81C2A5_x86__16_bit__real_mode__DOS__boot_sectors_, _DEC_WS_44931B1C_x86__32_bit__IA_32_, _DEC_WS_8A9FCA46_x86_64, _DEC_WS_F0CAC6B2_MIPS_R3000A__PlayStation__PlayStation_2_IOP_,
					_DEC_WS_382DAA78_Emotion_Engine_R5900__PlayStation_2_, _DEC_WS_4373C262_PlayStation_2_Vector_Unit_microcode__VU0__VU1_,
					_DEC_WS_E9B526A3_ARM11_MPCore__ARM_code__ARMv6K_with_VFPv2__3DS_, _DEC_WS_083F666B_ARM11_MPCore__Thumb_code__ARMv6K__3DS_,
					_DEC_WS_0F18FA85_ARM946E_S__ARM_code__ARMv5TE__3DS_and_DS_ARM9_, _DEC_WS_703F0069_ARM946E_S__Thumb_code__ARMv5TE__3DS_and_DS_ARM9_,
					_DEC_WS_5DFAB560_ARM7TDMI__ARM_code__ARMv4T__DS_ARM7__Game_Boy_Advance_, _DEC_WS_58B1E7BC_ARM7TDMI__Thumb_code__ARMv4T__DS_ARM7__Game_Boy_Advance_,
					_DEC_WS_CE44C9E4_PICA200_shader_microcode__3DS_GPU_ };
				size_t sSel = g_sDefaultChoice;
				for ( size_t I = 0; I < std::size( g_icArchitectures ); ++I ) {
					::SendMessageW( pwIsa->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsNames[I].c_str()) );
					if ( g_icArchitectures[I].ui32Architecture == oOpt.ui32Architecture && g_icArchitectures[I].ui32Model == oOpt.ui32Model &&
						g_icArchitectures[I].ui32Mode == oOpt.ui32Mode ) { sSel = I; }
				}
				::SendMessageW( pwIsa->Wnd(), CB_SETCURSEL, WPARAM( sSel ), 0 );
			}
			SetHex( CDisasmRawLayout::MX_RBI_BASE, oOpt.ui64Base );
			SetHex( CDisasmRawLayout::MX_RBI_OFFSET, oOpt.ui64Offset );
			if ( oOpt.ui64Length ) { SetHex( CDisasmRawLayout::MX_RBI_LENGTH, oOpt.ui64Length ); }
			if ( oOpt.bEntry ) { SetHex( CDisasmRawLayout::MX_RBI_ENTRY, oOpt.ui64Entry ); }
		}
		return CParent::InitDialog();
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmRawDialog::Close() {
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
	CWidget::LSW_HANDLED CDisasmRawDialog::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CDisasmRawLayout::MX_RBI_OK : {
				Accept();
				break;
			}
			case CDisasmRawLayout::MX_RBI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
				break;
			}
			default : { break; }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND from a menu or accelerator.
	 *
	 * \param _wId The command.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmRawDialog::MenuCommand( WORD _wId ) {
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
	 * Reads the controls, checks them, and closes the dialog if they are valid.
	 **/
	void CDisasmRawDialog::Accept() {
		if ( !m_pdData || !m_pdData->poOptions ) {
			::EndDialog( Wnd(), FALSE );
			return;
		}
		try {
			const CSecureWString swsTitle = _DEC_WS_18B37ED9_Open_Raw_Binary;
			auto fError = [&]( const CSecureWString &_swsText, WORD _wFocus ) {
				lsw::CBase::MessageBoxError( Wnd(), _swsText.c_str(), swsTitle.c_str() );
				CWidget * pwFocus = FindChild( _wFocus );
				if ( pwFocus ) { ::SetFocus( pwFocus->Wnd() ); }
			};
			CDisasmRawSource::MX_OPTIONS oNew;
			CWidget * pwIsa = FindChild( CDisasmRawLayout::MX_RBI_ISA );
			LRESULT lrSel = pwIsa ? ::SendMessageW( pwIsa->Wnd(), CB_GETCURSEL, 0, 0 ) : CB_ERR;
			if ( lrSel == CB_ERR || lrSel < 0 || size_t( lrSel ) >= std::size( g_icArchitectures ) ) { lrSel = LRESULT( g_sDefaultChoice ); }
			oNew.ui32Architecture = g_icArchitectures[lrSel].ui32Architecture;
			oNew.ui32Model = g_icArchitectures[lrSel].ui32Model;
			oNew.ui32Mode = g_icArchitectures[lrSel].ui32Mode;
			if ( !ParseHex( Text( CDisasmRawLayout::MX_RBI_BASE ), oNew.ui64Base ) ) {
				fError( _DEC_WS_7805A723_The_load_address_is_not_a_hexadecimal_number_, CDisasmRawLayout::MX_RBI_BASE );
				return;
			}
			const std::wstring wsOffset = Text( CDisasmRawLayout::MX_RBI_OFFSET );
			if ( !wsOffset.empty() && !ParseHex( wsOffset, oNew.ui64Offset ) ) {
				fError( _DEC_WS_B1317629_The_file_offset_is_not_a_hexadecimal_number_, CDisasmRawLayout::MX_RBI_OFFSET );
				return;
			}
			if ( oNew.ui64Offset >= m_pdData->ui64FileSize ) {
				fError( _DEC_WS_533DA1BC_The_file_offset_is_past_the_end_of_the_file_, CDisasmRawLayout::MX_RBI_OFFSET );
				return;
			}
			const std::wstring wsLength = Text( CDisasmRawLayout::MX_RBI_LENGTH );
			if ( !wsLength.empty() && (!ParseHex( wsLength, oNew.ui64Length ) || !oNew.ui64Length) ) {
				fError( _DEC_WS_ECA36BC6_The_length_is_not_a_hexadecimal_number_greater_than_0_, CDisasmRawLayout::MX_RBI_LENGTH );
				return;
			}
			const uint64_t ui64Left = m_pdData->ui64FileSize - oNew.ui64Offset;
			const uint64_t ui64Length = oNew.ui64Length ? std::min( oNew.ui64Length, ui64Left ) : ui64Left;
			const uint64_t ui64Space = CDisasmRawSource::AddressSpace( oNew.ui32Architecture );
			if ( (ui64Space && (oNew.ui64Base >= ui64Space || ui64Length > ui64Space - oNew.ui64Base)) || (!ui64Space && oNew.ui64Base + (ui64Length - 1) < oNew.ui64Base) ) {
				fError( _DEC_WS_1FCEAD3B_The_bytes_do_not_fit_in_the_address_space_of_this_instruction_set_at_this_load_address___Choose_a_lower_load_address_or_a_shorter_length_,
					CDisasmRawLayout::MX_RBI_BASE );
				return;
			}
			const std::wstring wsEntry = Text( CDisasmRawLayout::MX_RBI_ENTRY );
			if ( !wsEntry.empty() ) {
				if ( !ParseHex( wsEntry, oNew.ui64Entry ) ) {
					fError( _DEC_WS_E14F518E_The_entry_point_is_not_a_hexadecimal_number_, CDisasmRawLayout::MX_RBI_ENTRY );
					return;
				}
				if ( oNew.ui64Entry < oNew.ui64Base || oNew.ui64Entry - oNew.ui64Base >= ui64Length ) {
					fError( _DEC_WS_E4AEF4C3_The_entry_point_is_not_among_the_bytes_that_are_loaded_, CDisasmRawLayout::MX_RBI_ENTRY );
					return;
				}
				oNew.bEntry = true;
			}
			(*m_pdData->poOptions) = oNew;
			::EndDialog( Wnd(), TRUE );
		}
		catch ( ... ) { ::EndDialog( Wnd(), FALSE ); }
	}

	/**
	 * Writes a number into an edit control as hexadecimal.
	 *
	 * \param _wId The control.
	 * \param _ui64Value The value.
	 **/
	void CDisasmRawDialog::SetHex( WORD _wId, uint64_t _ui64Value ) {
		CWidget * pwEdit = FindChild( _wId );
		if ( !pwEdit ) { return; }
		std::wstring wsText;
		do {
			const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
			wsText.insert( wsText.begin(), wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + (ui32D - 10) ) );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		pwEdit->SetTextW( wsText.c_str() );
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _wId The control.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmRawDialog::Text( WORD _wId ) {
		CWidget * pwEdit = FindChild( _wId );
		if ( !pwEdit ) { return std::wstring(); }
		std::wstring wsText = pwEdit->GetTextW();
		while ( !wsText.empty() && (wsText.back() == L' ' || wsText.back() == L'\t') ) { wsText.pop_back(); }
		while ( !wsText.empty() && (wsText.front() == L' ' || wsText.front() == L'\t') ) { wsText.erase( wsText.begin() ); }
		return wsText;
	}

}	// namespace mx
