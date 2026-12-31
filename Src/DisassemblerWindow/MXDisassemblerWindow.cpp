#include "MXDisassemblerWindow.h"
#include "../Disassembler/MXDisasm3dsSource.h"
#include "../Disassembler/MXDisasmElfSource.h"
#include "../Disassembler/MXDisasmExport.h"
#include "../Disassembler/MXDisasmNativeSource.h"
#include "../Disassembler/MXDisasmNesSource.h"
#include "../Disassembler/MXDisasmPeSource.h"
#include "../Disassembler/MXDisasmProcessSource.h"
#include "../Disassembler/MXDisasmPsxSource.h"
#include "../Disassembler/MXDisasmRawSource.h"
#include "../Disassembler/MXLsCodeSsa.h"
#include "../Layouts/MXDisassemblerLayout.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Layouts/MXNumberInputLayout.h"
#include "../MemHack/MXWindowMemHack.h"
#include "../PE/MXPeWorksWindow.h"
#include "../Strings/MXStringDecoder.h"
#include "../Utilities/MXUtilities.h"
#include "MXDisasmAssembleDialog.h"
#include "MXDisasmEnumDialog.h"
#include "MXDisasmJumpDialog.h"
#include "MXDisasmRawDialog.h"
#include "MXDisasmSearchDialog.h"

#include <Base/LSWBase.h>
#include <Base/LSWWndClassEx.h>
#include <EEExpEval.h>
#include <Helpers/LSWHelpers.h>
#include <Rebar/LSWRebar.h>
#include <ToolBar/LSWToolBar.h>

#include <algorithm>
#include <commdlg.h>
#include <cwctype>
#include <filesystem>
#include <fstream>


namespace mx {

	// == Members.
	/** The window class. */
	ATOM CDisassemblerWindow::m_aAtom = 0;

	CDisassemblerWindow::CDisassemblerWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout.ChangeClass( reinterpret_cast<LPCWSTR>(m_aAtom) ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pmhMemHack( reinterpret_cast<CWindowMemHack *>(_ui64Data) ) {
		struct MX_ICON {
			wchar_t															wcGlyph;
			wchar_t															wcFallback;
			COLORREF														crColor;
		};
		const MX_ICON iIcons[MX_I_TOTAL] = {
			{ wchar_t( 0xE8E5 ), wchar_t( 0x2197 ), RGB( 0xC8, 0x82, 0x00 ) },
			{ wchar_t( 0xE977 ), wchar_t( 0x25A3 ), RGB( 0x00, 0x78, 0xD4 ) },
			{ wchar_t( 0xE72B ), wchar_t( 0x2190 ), RGB( 0x2B, 0x57, 0x9A ) },
			{ wchar_t( 0xE72A ), wchar_t( 0x2192 ), RGB( 0x2B, 0x57, 0x9A ) },
			{ wchar_t( 0xE721 ), wchar_t( 0x2315 ), RGB( 0x00, 0x83, 0x7A ) },
			{ wchar_t( 0xE9D9 ), wchar_t( 0x2699 ), RGB( 0x6B, 0x4F, 0xBB ) },
			{ wchar_t( 0xE8C8 ), wchar_t( 0x29C9 ), RGB( 0x44, 0x44, 0x44 ) },
			{ wchar_t( 0xE8A0 ), wchar_t( 0x25A4 ), RGB( 0x10, 0x7C, 0x10 ) },
			{ wchar_t( 0xE946 ), wchar_t( 0x24D8 ), RGB( 0x00, 0x63, 0xB1 ) },
			{ wchar_t( 0xE950 ), wchar_t( 0x25A6 ), RGB( 0xCA, 0x50, 0x10 ) },
			{ wchar_t( 0xE71B ), wchar_t( 0x21C4 ), RGB( 0xC2, 0x39, 0xB3 ) },
			{ wchar_t( 0xE968 ), wchar_t( 0x2387 ), RGB( 0x10, 0x8A, 0x3E ) },
			{ wchar_t( 0xE895 ), wchar_t( 0x21BB ), RGB( 0xC4, 0x2B, 0x1C ) },
		};
		int iSize = 24;
		HDC hScreen = ::GetDC( NULL );
		if ( hScreen ) {
			iSize = std::clamp( ::MulDiv( 24, ::GetDeviceCaps( hScreen, LOGPIXELSY ), 96 ), 16, 96 );
			::ReleaseDC( NULL, hScreen );
		}
		m_iImages.Create( iSize, iSize, ILC_COLOR32, MX_I_TOTAL, MX_I_TOTAL );
		for ( size_t I = 0; I < MX_I_TOTAL; ++I ) {
			HBITMAP hBitmap = CPeWorksWindow::GlyphBitmap( iIcons[I].wcGlyph, iIcons[I].wcFallback, std::wstring(), iIcons[I].crColor, iSize );
			m_iImageMap[I] = hBitmap ? m_iImages.Add( hBitmap ) : -1;
			if ( hBitmap ) { ::DeleteObject( hBitmap ); }
		}
	}
	CDisassemblerWindow::~CDisassemblerWindow() {
		if ( Wnd() ) {
			::KillTimer( Wnd(), MX_T_LIVE );
			::KillTimer( Wnd(), MX_T_SEARCH );
		}
		m_bLive = false;
		m_bScanning = false;
		if ( m_pdobOverview ) { m_pdobOverview->SetHost( nullptr ); }
		for ( size_t I = 0; I < MX_D_TABLES; ++I ) {
			if ( m_pdtpTables[I] ) { m_pdtpTables[I]->SetHost( nullptr ); }
		}
		if ( m_pdlvListing ) { m_pdlvListing->SetHost( nullptr ); }
		if ( m_pdcbContext ) { m_pdcbContext->SetHost( nullptr ); }
		if ( m_pdwpWorkspace ) { m_pdwpWorkspace->SetHost( nullptr ); }
		if ( m_pdipInspector ) { m_pdipInspector->SetHost( nullptr ); }
		if ( m_pdrpRegisters ) { m_pdrpRegisters->SetHost( nullptr ); }
		if ( m_pdxpXrefs ) { m_pdxpXrefs->SetHost( nullptr ); }
		if ( m_pdfpFlow ) { m_pdfpFlow->SetHost( nullptr ); }
		if ( m_pdfpCalls ) { m_pdfpCalls->SetHost( nullptr ); }
		if ( m_pdctTree ) { m_pdctTree->SetHost( nullptr ); }
	}

	// == Functions.
	/**
	 * Opens a NES ROM.
	 *
	 * \param _wsPath The path of the file.
	 * \return Returns true if the file was opened.
	 **/
	bool CDisassemblerWindow::OpenFile( const std::wstring &_wsPath, bool _bRaw ) {
		if ( !ConfirmDiscardPatches() ) { return false; }
		try {
			const std::filesystem::path pPath( _wsPath );
			std::error_code ecError;
			const uintmax_t uiSize = std::filesystem::file_size( pPath, ecError );
			if ( ecError || uiSize > 512ULL * 1024ULL * 1024ULL ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_110C83E4_The_file_could_not_be_read__or_it_is_larger_than_512_MiB_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			std::vector<uint8_t> vFile( static_cast<size_t>(uiSize) );
			std::ifstream ifFile( pPath, std::ios::binary );
			if ( !ifFile || (uiSize && !ifFile.read( reinterpret_cast<char *>(vFile.data()), std::streamsize( uiSize ) )) ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_56C7200E_The_file_could_not_be_read_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			if ( _bRaw ) {
				const bool bOpened = OpenRaw( std::move( vFile ), CSecureWString( pPath.filename().wstring() ) );
				if ( bOpened ) { m_wsFilePath = _wsPath; }
				return bOpened;
			}
			std::unique_ptr<CDisasmSource> upSource;
			uint32_t ui32Result = CDisasmNesSource::MX_LR_OK;
			const bool bPe = CDisasmPeSource::IsPe( vFile.data(), vFile.size() );
			if ( CDisasmElfSource::IsElf( vFile.data(), vFile.size() ) ) {
				std::unique_ptr<CDisasmElfSource> upElf = std::make_unique<CDisasmElfSource>();
				const uint32_t ui32Elf = upElf->Load( std::move( vFile ), CSecureWString( pPath.filename().wstring() ) );
				if ( ui32Elf != CDisasmElfSource::MX_LR_OK ) {
					CSecureWString swsError;
					switch ( ui32Elf ) {
						case CDisasmElfSource::MX_LR_UNSUPPORTED_MACHINE : { swsError = _DEC_WS_8AAEB55C_This_ELF_file_is_for_a_processor_that_The_Codefather_cannot_disassemble_yet__it_disassembles_little_endian_MIPS_for_the_PlayStation_and_PlayStation_2__ARM__x86__and_x86_64__; break; }
						case CDisasmElfSource::MX_LR_NOTHING_LOADED : { swsError = _DEC_WS_6F3DA275_This_ELF_file_has_nothing_to_load_; break; }
						case CDisasmElfSource::MX_LR_OUT_OF_MEMORY : { swsError = _DEC_WS_B570E9F0_There_is_not_enough_memory_to_load_this_ELF_file_; break; }
						default : { swsError = _DEC_WS_F7ADB399_The_headers_of_this_ELF_file_are_damaged_; }
					}
					lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
					return false;
				}
				upSource = std::move( upElf );
			}
			else if ( CDisasm3dsSource::Detect( vFile.data(), vFile.size() ) != CDisasm3dsSource::MX_F_NONE ) {
				std::unique_ptr<CDisasm3dsSource> up3ds = std::make_unique<CDisasm3dsSource>();
				const uint32_t ui32Ctr = up3ds->Load( std::move( vFile ), CSecureWString( pPath.filename().wstring() ) );
				if ( ui32Ctr != CDisasm3dsSource::MX_LR_OK ) {
					CSecureWString swsError;
					switch ( ui32Ctr ) {
						case CDisasm3dsSource::MX_LR_ENCRYPTED : { swsError = _DEC_WS_970F7FB7_This_3DS_file_is_encrypted___Decrypt_it_first__GodMode9_and_similar_tools_can__to_disassemble_it_; break; }
						case CDisasm3dsSource::MX_LR_NO_CODE : { swsError = _DEC_WS_73B3A218_This_3DS_file_holds_no_code__it_may_be_a_data_archive__such_as_a_CFA__; break; }
						case CDisasm3dsSource::MX_LR_BAD_COMPRESSION : { swsError = _DEC_WS_C9F8B972_The_compressed_code_of_this_3DS_file_is_damaged_; break; }
						case CDisasm3dsSource::MX_LR_OUT_OF_MEMORY : { swsError = _DEC_WS_D0CAFB73_There_is_not_enough_memory_to_load_this_3DS_file_; break; }
						default : { swsError = _DEC_WS_994EAC98_The_headers_of_this_3DS_file_are_damaged_; }
					}
					lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
					return false;
				}
				upSource = std::move( up3ds );
			}
			else if ( CDisasmPsxSource::IsPsx( vFile.data(), vFile.size() ) ) {
				std::unique_ptr<CDisasmPsxSource> upPsx = std::make_unique<CDisasmPsxSource>();
				const uint32_t ui32Psx = upPsx->Load( std::move( vFile ), CSecureWString( pPath.filename().wstring() ) );
				if ( ui32Psx != CDisasmPsxSource::MX_LR_OK && ui32Psx != CDisasmPsxSource::MX_LR_TRUNCATED ) {
					CSecureWString swsError;
					switch ( ui32Psx ) {
						case CDisasmPsxSource::MX_LR_OUT_OF_MEMORY : { swsError = _DEC_WS_A3F2697D_There_is_not_enough_memory_to_load_this_PlayStation_executable_; break; }
						default : { swsError = _DEC_WS_B51B073B_The_header_of_this_PlayStation_executable_is_damaged_; }
					}
					lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
					return false;
				}
				if ( ui32Psx == CDisasmPsxSource::MX_LR_TRUNCATED ) { ui32Result = CDisasmNesSource::MX_LR_TRUNCATED; }
				upSource = std::move( upPsx );
			}
			else if ( bPe ) {
				std::unique_ptr<CDisasmPeSource> upPe = std::make_unique<CDisasmPeSource>();
				const uint32_t ui32Pe = upPe->Load( std::move( vFile ), CSecureWString( pPath.filename().wstring() ) );
				if ( ui32Pe != CDisasmPeSource::MX_LR_OK ) {
					CSecureWString swsError;
					switch ( ui32Pe ) {
						case CDisasmPeSource::MX_LR_UNSUPPORTED_MACHINE : { swsError = _DEC_WS_EB0BAFCA_This_executable_is_for_a_processor_that_The_Codefather_cannot_disassemble_yet__it_disassembles_x86_and_x86_64_executables__; break; }
						case CDisasmPeSource::MX_LR_OUT_OF_MEMORY : { swsError = _DEC_WS_4C226A8E_There_is_not_enough_memory_to_load_this_executable_; break; }
						default : { swsError = _DEC_WS_3A20428B_The_headers_of_this_executable_are_damaged_; }
					}
					lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
					return false;
				}
				upSource = std::move( upPe );
			}
			else {
				std::unique_ptr<CDisasmNesSource> upNes = std::make_unique<CDisasmNesSource>();
				ui32Result = upNes->Load( vFile, CSecureWString( pPath.filename().wstring() ) );
				if ( ui32Result == CDisasmNesSource::MX_LR_NOT_NES ) {
					const bool bOpened = OpenRaw( std::move( vFile ), CSecureWString( pPath.filename().wstring() ) );
					if ( bOpened ) { m_wsFilePath = _wsPath; }
					return bOpened;
				}
				upSource = std::move( upNes );
			}
			if ( ui32Result != CDisasmNesSource::MX_LR_OK && ui32Result != CDisasmNesSource::MX_LR_TRUNCATED ) {
				CSecureWString swsError;
				switch ( ui32Result ) {
					case CDisasmNesSource::MX_LR_NOT_NES : { swsError = _DEC_WS_39D70FC1_This_is_neither_a_Windows_executable_nor_an_iNES_or_NES_2_0_ROM_; break; }
					case CDisasmNesSource::MX_LR_NO_PRG : { swsError = _DEC_WS_F0186381_The_header_of_this_ROM_gives_no_PRG_ROM_; break; }
					default : { swsError = _DEC_WS_2930FD25_The_file_is_too_small_to_be_a_NES_ROM_; }
				}
				lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			SetLive( false );
			m_bHaveCpu = false;
			m_cCpu = CDisasmDocument::MX_CPU();
			m_ddDoc.SetSource( std::move( upSource ) );
			m_wsFilePath = _wsPath;
			ForgetSource();
			DescribeSource();
			DocumentChanged();
			uint64_t ui64Entry = 0;
			if ( m_ddDoc.EntryPoint( ui64Entry ) ) { GoTo( ui64Entry, true ); }
			m_vBack.clear();
			if ( ui32Result == CDisasmNesSource::MX_LR_TRUNCATED ) { ViewStatus( _DEC_WS_B963EAFE_The_file_is_shorter_than_its_header_says__the_missing_bytes_are_shown_as_unreadable_, true ); }
			UpdateToolbar();
			return true;
		}
		catch ( ... ) {
			lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_56C7200E_The_file_could_not_be_read_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
			return false;
		}
	}

	/**
	 * Opens a file if it is not the file being disassembled already, then moves the caret to the address at which a byte of the
	 *	file is seen.  Used by other tools (such as PE Works) to show a place of a file in the disassembler.
	 *
	 * \param _wsPath The path of the file.
	 * \param _ui64Offset The offset of the byte in the file.
	 * \param _bFunction If true and the analysis did not find code at the address, a function is marked there and the file is
	 *	analyzed again.
	 * \return Returns true if the file is open and the caret was moved.
	 **/
	bool CDisassemblerWindow::OpenAndSelect( const std::wstring &_wsPath, uint64_t _ui64Offset, bool _bFunction ) {
		try {
			bool bSame = false;
			if ( m_ddDoc.Source() && !m_bLive && m_wsFilePath.size() ) {
				std::error_code ecError;
				bSame = std::filesystem::equivalent( std::filesystem::path( m_wsFilePath ), std::filesystem::path( _wsPath ), ecError ) && !ecError;
			}
			if ( !bSame && !OpenFile( _wsPath, false ) ) { return false; }
			const CDisasmSource * pdsSource = m_ddDoc.Source();
			if ( !pdsSource ) { return false; }
			uint64_t ui64Address = 0;
			size_t sSpace = SIZE_MAX;
			if ( pdsSource->AddressOfOffset( m_ddDoc.SpaceIndex(), _ui64Offset, ui64Address ) ) { sSpace = m_ddDoc.SpaceIndex(); }
			else {
				for ( size_t I = 0; I < pdsSource->Spaces(); ++I ) {
					if ( I != m_ddDoc.SpaceIndex() && pdsSource->AddressOfOffset( I, _ui64Offset, ui64Address ) ) {
						sSpace = I;
						break;
					}
				}
			}
			if ( sSpace == SIZE_MAX ) {
				std::wstring wsOff;
				CDisasmDocument::AppendHex( wsOff, _ui64Offset, 8 );
				CSecureWString swsMsg = CSecureWString( _DEC_WS_5EF4AA07_File_offset_0x );
				swsMsg += CSecureWString( wsOff.c_str() );
				swsMsg += CSecureWString( _DEC_WS_1FA9057B__is_not_loaded_into_memory__so_it_has_no_address_to_show_ );
				ViewStatus( swsMsg, true );
				return false;
			}
			if ( sSpace != m_ddDoc.SpaceIndex() && m_ddDoc.SetSpace( sSpace ) ) {
				ReadCpu();
				DocumentChanged();
			}
			const CDisasmAnalysis & daAnalysis = m_ddDoc.Analysis();
			if ( _bFunction && m_ddDoc.IsCodeSpace() && (daAnalysis.Flags( ui64Address ) & CDisasmAnalysis::MX_F_READABLE) &&
				!(daAnalysis.Flags( ui64Address ) & CDisasmAnalysis::MX_F_CODE_START) && m_ddDoc.Override( ui64Address ) == CDisasmAnalysis::MX_O_NONE ) {
				const bool bAlt = daAnalysis.HasModes() && (daAnalysis.ModeAt( ui64Address ) & MX_DM_THUMB);
				m_ddDoc.SetOverride( ui64Address, bAlt ? uint8_t( CDisasmAnalysis::MX_O_FUNCTION_ALT ) : uint8_t( CDisasmAnalysis::MX_O_FUNCTION ) );
				DocumentChanged();
			}
			GoTo( ui64Address, true );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Opens bytes as a raw binary after asking the user for the instruction set and where the bytes go.
	 *
	 * \param _vFile The bytes of the file.
	 * \param _swsName The name of the file.
	 * \return Returns true if the file was opened (false if the user cancelled or the bytes could not be placed).
	 **/
	bool CDisassemblerWindow::OpenRaw( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName ) {
		try {
			if ( _vFile.empty() ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_269F54C3_The_file_is_empty_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			CDisasmRawSource::MX_OPTIONS oOptions;
			CDisasmRawDialog::Suggest( _swsName, _vFile.size(), oOptions );
			if ( m_bRawOptions ) {
				oOptions = m_oRawOptions;
				if ( oOptions.ui64Offset >= _vFile.size() ) { oOptions.ui64Offset = 0; }
				oOptions.ui64Length = 0;
				oOptions.bEntry = false;
			}
			if ( !CDisasmRawDialog::Show( this, _swsName, _vFile.size(), oOptions ) ) { return false; }
			m_oRawOptions = oOptions;
			m_bRawOptions = true;
			std::unique_ptr<CDisasmRawSource> upRaw = std::make_unique<CDisasmRawSource>();
			const uint32_t ui32Result = upRaw->Load( std::move( _vFile ), _swsName, oOptions );
			if ( ui32Result != CDisasmRawSource::MX_LR_OK ) {
				CSecureWString swsError;
				switch ( ui32Result ) {
					case CDisasmRawSource::MX_LR_EMPTY : { swsError = _DEC_WS_5A770EF5_Nothing_is_left_to_load_after_the_file_offset_; break; }
					case CDisasmRawSource::MX_LR_DOES_NOT_FIT : { swsError = _DEC_WS_698D56AC_The_bytes_do_not_fit_in_the_address_space_of_this_instruction_set_at_this_load_address_; break; }
					case CDisasmRawSource::MX_LR_BAD_ENTRY : { swsError = _DEC_WS_E4AEF4C3_The_entry_point_is_not_among_the_bytes_that_are_loaded_; break; }
					case CDisasmRawSource::MX_LR_OUT_OF_MEMORY : { swsError = _DEC_WS_C6B400E6_There_is_not_enough_memory_to_load_this_file_; break; }
					default : { swsError = _DEC_WS_5EF1DDCA_The_Codefather_cannot_disassemble_this_instruction_set_; }
				}
				lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			SetLive( false );
			m_bHaveCpu = false;
			m_cCpu = CDisasmDocument::MX_CPU();
			m_ddDoc.SetSource( std::move( upRaw ) );
			m_wsFilePath.clear();
			ForgetSource();
			DescribeSource();
			DocumentChanged();
			uint64_t ui64Entry = 0;
			if ( m_ddDoc.EntryPoint( ui64Entry ) ) { GoTo( ui64Entry, true ); }
			m_vBack.clear();
			UpdateToolbar();
			return true;
		}
		catch ( ... ) {
			lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_56C7200E_The_file_could_not_be_read_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
			return false;
		}
	}

	/**
	 * Disassembles the process MHS X is attached to: the emulated memory if Emulation View is on, otherwise the modules of the
	 *	process itself.
	 *
	 * \return Returns true if the process was opened.
	 **/
	bool CDisassemblerWindow::OpenProcess() {
		if ( !ConfirmDiscardPatches() ) { return false; }
		try {
			if ( !m_pmhMemHack || (!m_pmhMemHack->Process().IsEmulated() && !(m_pmhMemHack->Process().ProcIsOpened() && m_pmhMemHack->Process().Readable())) ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_E0FC6C0C_MHS_X_is_not_attached_to_a_process___Open_a_process_in_MHS_X_first__to_disassemble_an_emulator___s_game__also_turn_on_Emulation_View_with_Ctrl_Shift_E__ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			if ( !m_pmhMemHack->Process().IsEmulated() ) { return OpenNativeProcess(); }
			std::unique_ptr<CDisasmProcessSource> upSource = std::make_unique<CDisasmProcessSource>( &m_pmhMemHack->Process() );
			if ( !upSource->Spaces() ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_8C54ED65_The_emulator_does_not_describe_any_memory_that_can_be_disassembled_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			m_ddDoc.SetSource( std::unique_ptr<CDisasmSource>( upSource.release() ) );
			m_wsFilePath.clear();
			ForgetSource();
			DescribeSource();
			ReadCpu();
			uint64_t ui64Pc = 0;
			bool bExact = false;
			const bool bPc = CurrentInstruction( ui64Pc, bExact );
			if ( bPc ) { m_ddDoc.EnsureCode( ui64Pc, bExact ); }
			DocumentChanged();
			if ( bPc && m_ddDoc.LineOf( ui64Pc ) != SIZE_MAX ) { GoTo( ui64Pc, false ); }
			else { GoToEntry( CDisasmAnalysis::MX_EK_RESET ); }
			m_vBack.clear();
			SetLive( true );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Informs the window that MHS X began viewing emulated memory (Emulation View was turned on).  The emulated memory is
	 *	disassembled unless a file is open, which is left alone (the status bar says how to switch).
	 *
	 * \return Returns true if the emulated memory is now being disassembled.
	 **/
	bool CDisassemblerWindow::EmulationStarted() {
		try {
			if ( !m_pmhMemHack || !m_pmhMemHack->Process().IsEmulated() ) { return false; }
			if ( m_ddDoc.Source() && m_wsFilePath.size() ) {
				ViewStatus( _DEC_WS_62F07D33_Emulation_View_is_on___Choose_File_____Disassemble_Process__Ctrl_Shift_P__to_disassemble_the_emulated_memory_instead_of_this_file_, false );
				return false;
			}
			return OpenProcess();
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Disassembles the modules of the (non-emulated) process MHS X is attached to.
	 *
	 * \return Returns true if the process was opened.
	 **/
	bool CDisassemblerWindow::OpenNativeProcess() {
		try {
			std::unique_ptr<CDisasmNativeSource> upSource = std::make_unique<CDisasmNativeSource>( std::make_unique<CDisasmMhsProcessAccess>( &m_pmhMemHack->Process() ) );
			if ( !upSource->Spaces() ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_F579DB91_The_modules_of_the_process_could_not_be_listed_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			SetLive( false );
			m_bHaveCpu = false;
			m_cCpu = CDisasmDocument::MX_CPU();
			m_ddDoc.SetSource( std::move( upSource ) );
			m_wsFilePath.clear();
			ForgetSource();
			DescribeSource();
			DocumentChanged();
			uint64_t ui64Entry = 0;
			if ( m_ddDoc.EntryPoint( ui64Entry ) ) { GoTo( ui64Entry, false ); }
			m_vBack.clear();
			UpdateToolbar();
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::InitDialog() {
		CToolBar * ptbToolBar = static_cast<CToolBar *>(FindChild( CDisassemblerLayout::MX_W_TOOLBAR0 ));
		CRebar * prRebar = static_cast<CRebar *>(FindChild( CDisassemblerLayout::MX_W_REBAR0 ));
		if ( ptbToolBar && prRebar ) {
			ptbToolBar->SetImageList( 0, m_iImages );
			const TBBUTTON bButtons[] = {
				{ m_iImageMap[MX_I_OPEN],			CDisassemblerLayout::MX_M_FILE_OPEN,				TBSTATE_ENABLED,	BTNS_AUTOSIZE,					{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_PROCESS],		CDisassemblerLayout::MX_M_FILE_PROCESS,				TBSTATE_ENABLED,	BTNS_AUTOSIZE,					{ 0 },		0,		0 },
				{ -1,								0,													TBSTATE_ENABLED,	BTNS_SEP,						{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_BACK],			CDisassemblerLayout::MX_M_NAVIGATE_BACK,			0,					BTNS_AUTOSIZE | BTNS_DROPDOWN,	{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_FORWARD],		CDisassemblerLayout::MX_M_NAVIGATE_FORWARD,			0,					BTNS_AUTOSIZE | BTNS_DROPDOWN,	{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_GOTO],			CDisassemblerLayout::MX_M_NAVIGATE_GOTO,			0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
				{ -1,								0,													TBSTATE_ENABLED,	BTNS_SEP,						{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_ANALYZE],		CDisassemblerLayout::MX_M_ANALYZE_AGAIN,			0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_LIVE],			CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC,		0,					BTNS_AUTOSIZE | BTNS_CHECK,		{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_COPY],			CDisassemblerLayout::MX_M_EDIT_COPY,				0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
				{ -1,								0,													TBSTATE_ENABLED,	BTNS_SEP,						{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_WORKSPACE],		CDisassemblerLayout::MX_M_VIEW_WORKSPACE,			TBSTATE_ENABLED,	BTNS_AUTOSIZE | BTNS_CHECK,		{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_INSPECTOR],		CDisassemblerLayout::MX_M_VIEW_INSPECTOR,			TBSTATE_ENABLED,	BTNS_AUTOSIZE | BTNS_CHECK,		{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_REGISTERS],		CDisassemblerLayout::MX_M_VIEW_REGISTERS,			TBSTATE_ENABLED,	BTNS_AUTOSIZE | BTNS_CHECK,		{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_XREFS],			CDisassemblerLayout::MX_M_VIEW_XREFS,				TBSTATE_ENABLED,	BTNS_AUTOSIZE | BTNS_CHECK,		{ 0 },		0,		0 },
				{ m_iImageMap[MX_I_FLOW],			CDisassemblerLayout::MX_M_VIEW_FLOW,				TBSTATE_ENABLED,	BTNS_AUTOSIZE | BTNS_CHECK,		{ 0 },		0,		0 },
			};
			const LRESULT lrExStyle = ::SendMessageW( ptbToolBar->Wnd(), TB_GETEXTENDEDSTYLE, 0, 0 );
			::SendMessageW( ptbToolBar->Wnd(), TB_SETEXTENDEDSTYLE, 0, static_cast<LPARAM>(lrExStyle | TBSTYLE_EX_DRAWDDARROWS) );
			ptbToolBar->AddButtons( bButtons, std::size( bButtons ) );
			prRebar->SetImageList( m_iImages );
			LSW_REBARBANDINFO riRebarInfo;
			riRebarInfo.SetColors( ::GetSysColor( COLOR_BTNTEXT ), ::GetSysColor( COLOR_BTNFACE ) );
			riRebarInfo.SetStyle( RBBS_CHILDEDGE | RBBS_FIXEDBMP );
			riRebarInfo.SetChild( ptbToolBar->Wnd() );
			riRebarInfo.SetChildSize( ptbToolBar->GetMinBoundingRect().Width(), ptbToolBar->GetMinBoundingRect().Height() );
			riRebarInfo.SetId( CDisassemblerLayout::MX_W_TOOLBAR0 );
			prRebar->InsertBand( -1, riRebarInfo );
			const LSW_RECT rRebarRect = ClientRect( this );
			::MoveWindow( prRebar->Wnd(), 0, 0, rRebarRect.Width(), prRebar->WindowRect( this ).Height(), FALSE );
			prRebar->UpdateRects();
		}

		m_pdcbContext = new( std::nothrow ) CDisasmContextBar( CPeControl::ChildLayout( CDisassemblerLayout::MX_W_CONTEXT_BAR, WS_CLIPCHILDREN ), this );
		if ( m_pdcbContext ) { m_pdcbContext->SetHost( this ); }
		m_pdobOverview = new( std::nothrow ) CDisasmOverviewBar( CPeControl::ChildLayout( CDisassemblerLayout::MX_W_OVERVIEW, 0 ), this );
		if ( m_pdobOverview ) { m_pdobOverview->SetHost( this ); }

		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( pmsSplitter ) {
			m_pdlvListing = static_cast<CDisasmListingView *>(FindChild( CDisassemblerLayout::MX_W_LISTING ));
			if ( m_pdlvListing ) {
				m_pdlvListing->SetHost( this );
				CMultiSplitter::LSW_DT_ATTACH aAttach;
				aAttach.atAttachTo = CMultiSplitter::LSW_AT_RIGHT;
				aAttach.dwId = pmsSplitter->RootId();
				aAttach.pwWidget = m_pdlvListing;
				pmsSplitter->Attach( aAttach );
			}
			pmsSplitter->ShowCursor( true );
		}
		PlaceContextBar();
		ForceSizeUpdate();
		for ( size_t I = 0; I < MX_D_DEFAULT; ++I ) { ShowDock( I ); }
		if ( pmsSplitter ) { pmsSplitter->ForceSizeUpdate(); }

		HMENU hMenu = ::GetMenu( Wnd() );
		if ( hMenu ) {
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_EDIT_COPY, FCONTROL, 'C' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_EDIT_RENAME, 0, 'N' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_EDIT_COMMENT, 0, VK_OEM_1 );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_NAVIGATE_FOLLOW, 0, VK_RETURN );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_NAVIGATE_XREFS, 0, 'X' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_ANALYZE_CODE, 0, 'C' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_ANALYZE_DATA, 0, 'D' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_ANALYZE_FUNCTION, 0, 'P' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_ANALYZE_UNDEFINE, 0, 'U' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_ANALYZE_SWITCH_MODE, 0, 'T' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_OPERAND_HEX, 0, 'H' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_OPERAND_DECIMAL, 0, 'H' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_OPERAND_BINARY, 0, 'B' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_OPERAND_CHAR, 0, 'R' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_OPERAND_OFFSET, 0, 'O' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_OPERAND_ENUM, 0, 'M' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_DATA_STRING, 0, 'A' );
			AddShortcutText( hMenu, CDisassemblerLayout::MX_M_DATA_ARRAY, 0, VK_MULTIPLY );
		}

		UpdateStatusParts();
		DescribeSource();
		DocumentChanged();
		if ( m_pmhMemHack && (m_pmhMemHack->Process().IsEmulated() || (m_pmhMemHack->Process().ProcIsOpened() && m_pmhMemHack->Process().Readable())) ) { OpenProcess(); }
		FocusListing();
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_COMMAND.
	 *
	 * \param _wCtrlCode The notification code.
	 * \param _wId The command.
	 * \param _pwSrc The control.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			const bool bSource = m_ddDoc.Source() != nullptr;
			switch ( _wId ) {
				case CDisassemblerLayout::MX_M_FILE_OPEN : {
					OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
					CSecureWString swsFileName;
					swsFileName.resize( 0xFFFF + 2 );
					CSecureWString swsFilter = _DEC_WS_177598B3_All_Supported_Files___nes___exe___dll___sys___ocx___cpl___scr___drv___efi___mui___elf___axf___irx___erx___psx___so___o___3dsx___cxi___app___cci___3ds___cia___firm___bin___shbin___bcsh_Windows_Executables___exe___dll___sys___ocx___cpl___scr___drv___efi___mui_ELF_Files__PlayStation_2__ARM__and_Others____elf___axf___irx___erx___so___o_Nintendo_3DS_Files__3DSX__CXI__CCI__CIA__FIRM__Shaders____3dsx___cxi___app___cci___3ds___cia___firm___bin___shbin___bcsh_PlayStation_Executables__PS_X_EXE____exe___psx_NES_ROMs____nes____nes_All_Files____________;
					for ( auto & wcC : swsFilter ) {
						if ( wcC == L'|' ) { wcC = L'\0'; }
					}
					ofnOpenFile.hwndOwner = Wnd();
					ofnOpenFile.lpstrFilter = swsFilter.c_str();
					ofnOpenFile.lpstrFile = &swsFileName[0];
					ofnOpenFile.nMaxFile = DWORD( swsFileName.size() );
					ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
					if ( ::GetOpenFileNameW( &ofnOpenFile ) ) { OpenFile( ofnOpenFile.lpstrFile ); }
					break;
				}
				case CDisassemblerLayout::MX_M_FILE_OPEN_RAW : {
					OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
					CSecureWString swsFileName;
					swsFileName.resize( 0xFFFF + 2 );
					CSecureWString swsFilter = _DEC_WS_77DB50FC_All_Files___________Binary_Files___bin___rom___img___com___sys___fw___raw__;
					for ( auto & wcC : swsFilter ) {
						if ( wcC == L'|' ) { wcC = L'\0'; }
					}
					ofnOpenFile.hwndOwner = Wnd();
					ofnOpenFile.lpstrFilter = swsFilter.c_str();
					ofnOpenFile.lpstrFile = &swsFileName[0];
					ofnOpenFile.nMaxFile = DWORD( swsFileName.size() );
					ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
					if ( ::GetOpenFileNameW( &ofnOpenFile ) ) { OpenFile( ofnOpenFile.lpstrFile, true ); }
					break;
				}
				case CDisassemblerLayout::MX_M_FILE_PROCESS : {
					OpenProcess();
					break;
				}
				case CDisassemblerLayout::MX_M_FILE_CLOSE : {
					if ( !ConfirmDiscardPatches() ) { break; }
					if ( !bSource ) {
						::DestroyWindow( Wnd() );
						return LSW_H_HANDLED;
					}
					SetLive( false );
					m_ddDoc.Close();
					m_wsFilePath.clear();
					m_bHaveCpu = false;
					m_cCpu = CDisasmDocument::MX_CPU();
					ForgetSource();
					DescribeSource();
					DocumentChanged();
					break;
				}
				case CDisassemblerLayout::MX_M_EDIT_COPY : {
					if ( m_pdlvListing ) { CopyText( m_pdlvListing->SelectedText() ); }
					break;
				}
				case CDisassemblerLayout::MX_M_EDIT_COPY_ADDRESS : {
					if ( m_pdlvListing && m_pdlvListing->HasCaret() ) { CopyText( m_ddDoc.AddressText( m_pdlvListing->CaretAddress(), true ) ); }
					break;
				}
				case CDisassemblerLayout::MX_M_EDIT_COPY_FUNCTION : {
					if ( !m_pdlvListing || !m_pdlvListing->HasCaret() ) { break; }
					const uint32_t ui32Func = m_ddDoc.Analysis().FunctionAt( m_pdlvListing->CaretAddress() );
					if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { break; }
					const CDisasmAnalysis::MX_FUNCTION & fFunc = m_ddDoc.Analysis().Functions()[ui32Func];
					const size_t sFirst = m_ddDoc.FirstLineOf( fFunc.ui64Start ), sLast = m_ddDoc.LineOf( fFunc.ui64End - 1 );
					if ( sFirst != SIZE_MAX && sLast != SIZE_MAX ) { CopyText( m_pdlvListing->LinesText( sFirst, sLast ) ); }
					break;
				}
				case CDisassemblerLayout::MX_M_EDIT_COPY_LS_CODE : {
					if ( !m_pdlvListing || !m_pdlvListing->HasCaret() ) { break; }
					const uint32_t ui32Func = m_ddDoc.Analysis().FunctionAt( m_pdlvListing->CaretAddress() );
					if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { break; }
					CLsFunction lfFunc;
					if ( lfFunc.Build( m_ddDoc, m_ddDoc.Analysis().Functions()[ui32Func].ui64Start ) != CLsFunction::MX_FR_OK ) {
						::MessageBeep( MB_ICONWARNING );
						break;
					}
					lfFunc.Simplify();
					std::vector<std::wstring> vLines;
					lfFunc.Print( vLines );
					CSecureWString swsText = m_ddDoc.FunctionName( ui32Func );
					swsText.push_back( L':' );
					for ( const auto & wsLine : vLines ) {
						swsText.push_back( L'\r' );
						swsText.push_back( L'\n' );
						swsText += wsLine;
					}
					swsText.push_back( L'\r' );
					swsText.push_back( L'\n' );
					CopyText( swsText );
					break;
				}
				case CDisassemblerLayout::MX_M_EDIT_RENAME : {
					if ( !bSource ) { break; }
					ShowDock( MX_D_INSPECTOR );
					if ( m_pdipInspector ) { m_pdipInspector->FocusLabel(); }
					break;
				}
				case CDisassemblerLayout::MX_M_EDIT_COMMENT : {
					if ( !bSource ) { break; }
					ShowDock( MX_D_INSPECTOR );
					if ( m_pdipInspector ) { m_pdipInspector->FocusComment(); }
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_WORKSPACE : { ToggleDock( MX_D_WORKSPACE ); break; }
				case CDisassemblerLayout::MX_M_VIEW_INSPECTOR : { ToggleDock( MX_D_INSPECTOR ); break; }
				case CDisassemblerLayout::MX_M_VIEW_REGISTERS : { ToggleDock( MX_D_REGISTERS ); break; }
				case CDisassemblerLayout::MX_M_VIEW_XREFS : { ToggleDock( MX_D_XREFS ); break; }
				case CDisassemblerLayout::MX_M_VIEW_FLOW : { ToggleDock( MX_D_FLOW ); break; }
				case CDisassemblerLayout::MX_M_VIEW_NAMES : {}
				case CDisassemblerLayout::MX_M_VIEW_IMPORTS : {}
				case CDisassemblerLayout::MX_M_VIEW_EXPORTS : {}
				case CDisassemblerLayout::MX_M_VIEW_SEGMENTS : {}
				case CDisassemblerLayout::MX_M_VIEW_STRINGS : {}
				case CDisassemblerLayout::MX_M_VIEW_RESULTS : {}
				case CDisassemblerLayout::MX_M_VIEW_PATCHES : {
					const size_t sDock = MX_D_FIRST_TABLE + size_t( _wId - CDisassemblerLayout::MX_M_VIEW_NAMES );
					const bool bWasShown = m_pddDocks[sDock] != nullptr;
					ToggleDock( sDock );
					if ( !bWasShown && TablePanel( sDock ) ) { TablePanel( sDock )->FocusFilter(); }
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_CALLS : { ToggleDock( MX_D_CALLS ); break; }
				case CDisassemblerLayout::MX_M_VIEW_CALLTREE : { ToggleDock( MX_D_CALLTREE ); break; }
				case CDisassemblerLayout::MX_M_VIEW_OVERVIEW : {
					m_bOverview = !m_bOverview;
					PlaceContextBar();
					ForceSizeUpdate();
					CMultiSplitter * pmsSplitter = MultiSplitter();
					if ( pmsSplitter ) { pmsSplitter->ForceSizeUpdate(); }
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_JUMP : { JumpAnywhere(); break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_HISTORY : {
					POINT pPt = {};
					::GetCursorPos( &pPt );
					ShowHistoryMenu( pPt.x, pPt.y, true, true );
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_NEXT_USE : {}
				case CDisassemblerLayout::MX_M_NAVIGATE_PREV_USE : {
					if ( !m_pdlvListing || m_wsHighlight.empty() ) {
						ViewStatus( _DEC_WS_FF990E32_Click_a_register_or_a_name_first__every_use_of_it_is_highlighted_, true );
						break;
					}
					if ( !m_pdlvListing->FindHighlight( _wId == CDisassemblerLayout::MX_M_NAVIGATE_NEXT_USE ) ) {
						CSecureWString swsMsg = _DEC_WS_B3483D2A_Nothing_else_uses_;
						swsMsg += m_wsHighlight;
						swsMsg.push_back( L'.' );
						ViewStatus( swsMsg, true );
					}
					else { FocusListing(); }
					break;
				}
				case CDisassemblerLayout::MX_M_SEARCH_FIND : { ShowSearch( CDisasmSearch::MX_SK_TOTAL ); break; }
				case CDisassemblerLayout::MX_M_SEARCH_BYTES : { ShowSearch( CDisasmSearch::MX_SK_BYTES ); break; }
				case CDisassemblerLayout::MX_M_SEARCH_TEXT : { ShowSearch( CDisasmSearch::MX_SK_LISTING ); break; }
				case CDisassemblerLayout::MX_M_SEARCH_NEXT : { RunSearch( false ); break; }
				case CDisassemblerLayout::MX_M_SEARCH_PREVIOUS : { RunSearch( true ); break; }
				case CDisassemblerLayout::MX_M_SEARCH_STOP : { StopScan( true ); break; }
				case CDisassemblerLayout::MX_M_VIEW_RESET_LAYOUT : {
					ResetLayout();
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_LOWERCASE : {
					m_ddDoc.SetOptions( m_ddDoc.Options() ^ CDisasmDocument::MX_O_LOWERCASE );
					DocumentChanged();
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_HARDWARE_NAMES : {
					m_ddDoc.SetOptions( m_ddDoc.Options() ^ CDisasmDocument::MX_O_HARDWARE_NAMES );
					DocumentChanged();
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_ARROWS : {
					m_bArrows = !m_bArrows;
					if ( m_pdlvListing ) { m_pdlvListing->SetOptions( m_bShowBytes, m_bArrows, m_bShowStack ); }
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_BYTES : {
					m_bShowBytes = !m_bShowBytes;
					if ( m_pdlvListing ) { m_pdlvListing->SetOptions( m_bShowBytes, m_bArrows, m_bShowStack ); }
					break;
				}
				case CDisassemblerLayout::MX_M_VIEW_STACK : {
					m_bShowStack = !m_bShowStack;
					if ( m_pdlvListing ) { m_pdlvListing->SetOptions( m_bShowBytes, m_bArrows, m_bShowStack ); }
					break;
				}
				case CDisassemblerLayout::MX_M_OPERAND_DEFAULT : { FormatCaretOperand( CDisasmDocument::MX_OK_DEFAULT ); break; }
				case CDisassemblerLayout::MX_M_OPERAND_HEX : { FormatCaretOperand( CDisasmDocument::MX_OK_HEX ); break; }
				case CDisassemblerLayout::MX_M_OPERAND_DECIMAL : { FormatCaretOperand( CDisasmDocument::MX_OK_DECIMAL ); break; }
				case CDisassemblerLayout::MX_M_OPERAND_BINARY : { FormatCaretOperand( CDisasmDocument::MX_OK_BINARY ); break; }
				case CDisassemblerLayout::MX_M_OPERAND_CHAR : { FormatCaretOperand( CDisasmDocument::MX_OK_CHAR ); break; }
				case CDisassemblerLayout::MX_M_OPERAND_OFFSET : { FormatCaretOperand( CDisasmDocument::MX_OK_OFFSET ); break; }
				case CDisassemblerLayout::MX_M_OPERAND_ENUM : { ChooseEnum(); break; }
				case CDisassemblerLayout::MX_M_OPERAND_TOGGLE : {
					if ( !m_pdlvListing || !m_pdlvListing->HasCaret() ) { break; }
					uint8_t ui8Op = 0;
					uint64_t ui64Value = 0;
					uint32_t ui32Bits = 0;
					if ( !m_ddDoc.FormattableOperand( m_pdlvListing->CaretAddress(), ui8Op, ui64Value, ui32Bits ) ) { break; }
					FormatCaretOperand( m_ddDoc.OperandFormatAt( m_pdlvListing->CaretAddress(), ui8Op ).ui8Kind == CDisasmDocument::MX_OK_DECIMAL ?
						uint8_t( CDisasmDocument::MX_OK_HEX ) : uint8_t( CDisasmDocument::MX_OK_DECIMAL ) );
					break;
				}
				case CDisassemblerLayout::MX_M_DATA_BYTE : { DefineCaret( CDisasmDocument::MX_DT_BYTE ); break; }
				case CDisassemblerLayout::MX_M_DATA_WORD : { DefineCaret( CDisasmDocument::MX_DT_WORD ); break; }
				case CDisassemblerLayout::MX_M_DATA_DWORD : { DefineCaret( CDisasmDocument::MX_DT_DWORD ); break; }
				case CDisassemblerLayout::MX_M_DATA_QWORD : { DefineCaret( CDisasmDocument::MX_DT_QWORD ); break; }
				case CDisassemblerLayout::MX_M_DATA_FLOAT : { DefineCaret( CDisasmDocument::MX_DT_FLOAT ); break; }
				case CDisassemblerLayout::MX_M_DATA_DOUBLE : { DefineCaret( CDisasmDocument::MX_DT_DOUBLE ); break; }
				case CDisassemblerLayout::MX_M_DATA_POINTER : { DefineCaret( CDisasmDocument::MX_DT_POINTER ); break; }
				case CDisassemblerLayout::MX_M_DATA_STRING : { DefineCaret( CDisasmDocument::MX_DT_STRING ); break; }
				case CDisassemblerLayout::MX_M_DATA_STRING16 : { DefineCaret( CDisasmDocument::MX_DT_STRING16 ); break; }
				case CDisassemblerLayout::MX_M_DATA_ARRAY : { ArrayCaret(); break; }
				case CDisassemblerLayout::MX_M_DATA_UNDEFINE : { DefineCaret( CDisasmDocument::MX_DT_NONE ); break; }
				case CDisassemblerLayout::MX_M_EDIT_ENUMS : { EditEnums(); break; }
				case CDisassemblerLayout::MX_M_EDIT_ASSEMBLE : { AssembleAtCaret( false ); break; }
				case CDisassemblerLayout::MX_M_EDIT_BYTES : { AssembleAtCaret( true ); break; }
				case CDisassemblerLayout::MX_M_EDIT_NOP : { FillWithNops(); break; }
				case CDisassemblerLayout::MX_M_EDIT_REVERT : { RevertSelection(); break; }
				case CDisassemblerLayout::MX_M_EDIT_REVERT_ALL : {
					const size_t sCount = m_ddDoc.Patches().Patches().size();
					if ( !sCount ) { break; }
					std::wstring wsAsk = CSecureWString( _DEC_WS_1DA41083_Put_back_the_original_bytes_of_every_change__ );
					wsAsk += std::to_wstring( sCount );
					wsAsk += sCount == 1 ? CSecureWString( _DEC_WS_7DA252A3__change__ ) : CSecureWString( _DEC_WS_56758C01__changes__ );
					if ( ::MessageBoxW( Wnd(), wsAsk.c_str(), CSecureWString( _DEC_WS_0854C44B_Revert_All_Changes ).c_str(), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 ) != IDYES ) { break; }
					const size_t sDone = m_ddDoc.RevertAllPatches();
					DocumentChanged();
					if ( sDone != sCount ) { ViewStatus( _DEC_WS_03F8F628_Some_changes_could_not_be_undone__the_memory_could_not_be_written__, true ); }
					else { ViewStatus( _DEC_WS_CC0B6AA8_Every_change_was_undone_, false ); }
					break;
				}
				case CDisassemblerLayout::MX_M_FILE_SAVE_PATCHED : { SavePatchedFile(); break; }
				case CDisassemblerLayout::MX_M_FILE_EXPORT_PATCHES : { ExportPatches(); break; }
				case CDisassemblerLayout::MX_M_FILE_IMPORT_PATCHES : { ImportPatches(); break; }
				case CDisassemblerLayout::MX_M_FILE_EXPORT : { ExportListing( false ); break; }
				case CDisassemblerLayout::MX_M_EDIT_EXPORT_SELECTION : { ExportListing( true ); break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_GOTO : {
					if ( m_pdcbContext && bSource ) { m_pdcbContext->FocusGoTo(); }
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_BACK : {
					if ( m_bScanning ) {
						StopScan( true );
						break;
					}
					StepHistory( true, 1 );
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_FORWARD : {
					StepHistory( false, 1 );
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_FOLLOW : {
					uint64_t ui64Target = 0;
					if ( m_pdlvListing && m_pdlvListing->CaretTarget( ui64Target ) ) {
						const CDisasmDocument::MX_FAR_REF * pfrFar = m_ddDoc.FarRef( m_pdlvListing->CaretAddress() );
						if ( pfrFar && pfrFar->ui64To == ui64Target ) {
							const uint32_t ui32Bank = pfrFar->ui32Bank;
							BankChosen( ui32Bank );
						}
						GoTo( ui64Target, true );
					}
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_XREFS : {
					ShowDock( MX_D_XREFS );
					if ( m_pdxpXrefs && m_pdxpXrefs->Wnd() && m_pdxpXrefs->Count() ) { ::SetFocus( m_pdxpXrefs->Wnd() ); }
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_RESET : { GoToEntry( CDisasmAnalysis::MX_EK_RESET ); break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_NMI : { GoToEntry( CDisasmAnalysis::MX_EK_NMI ); break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_IRQ : { GoToEntry( CDisasmAnalysis::MX_EK_IRQ ); break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_PC : {
					ReadCpu();
					uint64_t ui64Pc = 0;
					bool bExact = false;
					if ( !CurrentInstruction( ui64Pc, bExact ) ) {
						ViewStatus( _DEC_WS_6B7857FB_The_program_counter_is_known_only_while_disassembling_a_running_emulator_, true );
						break;
					}
					if ( m_ddDoc.EnsureCode( ui64Pc, bExact ) ) { DocumentChanged(); }
					GoTo( ui64Pc, true );
					break;
				}
				case CDisassemblerLayout::MX_M_NAVIGATE_NEXT_FUNCTION : { StepFunction( true ); break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_PREV_FUNCTION : { StepFunction( false ); break; }
				case CDisassemblerLayout::MX_M_ANALYZE_AGAIN : {
					if ( !bSource ) { break; }
					if ( m_ddDoc.Source()->Live() ) { m_ddDoc.RefreshLive(); }
					m_ddDoc.Reanalyze();
					ReadCpu();
					DocumentChanged();
					break;
				}
				case CDisassemblerLayout::MX_M_ANALYZE_CODE : { OverrideCaret( CDisasmAnalysis::MX_O_CODE ); break; }
				case CDisassemblerLayout::MX_M_ANALYZE_DATA : { CycleData(); break; }
				case CDisassemblerLayout::MX_M_ANALYZE_FUNCTION : { OverrideCaret( CDisasmAnalysis::MX_O_FUNCTION ); break; }
				case CDisassemblerLayout::MX_M_ANALYZE_SWITCH_MODE : { SwitchModeCaret(); break; }
				case CDisassemblerLayout::MX_M_ANALYZE_UNDEFINE : {
					uint64_t ui64DefStart = 0;
					CDisasmDocument::MX_DATA_DEF ddDef;
					if ( m_pdlvListing && m_pdlvListing->HasCaret() && m_ddDoc.DataDefAt( m_pdlvListing->CaretAddress(), ui64DefStart, ddDef ) ) { DefineCaret( CDisasmDocument::MX_DT_NONE ); }
					else { OverrideCaret( CDisasmAnalysis::MX_O_NONE ); }
					break;
				}
				case CDisassemblerLayout::MX_M_ANALYZE_UNDOCUMENTED : {
					m_ddDoc.SetOptions( m_ddDoc.Options() ^ CDisasmDocument::MX_O_UNDOCUMENTED );
					DocumentChanged();
					break;
				}
				case CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC : {
					SetLive( !m_bLive );
					break;
				}
				case CDisassemblerLayout::MX_M_ANALYZE_FOLLOW_PC : {
					m_bFollowPc = !m_bFollowPc;
					if ( m_bFollowPc && !m_bLive ) { SetLive( true ); }
					if ( m_pdcbContext ) { m_pdcbContext->Update( m_bLive, m_bFollowPc ); }
					break;
				}
				default : { return LSW_H_CONTINUE; }
			}
		}
		catch ( ... ) {}
		UpdateToolbar();
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::Close() {
		if ( !ConfirmDiscardPatches() ) { return LSW_H_HANDLED; }
		::KillTimer( Wnd(), MX_T_LIVE );
		::DestroyWindow( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_ERASEBKGND.
	 *
	 * \param _hDc The device context.
	 * \return Returns LSW_H_HANDLED.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::EraseBkgnd( HDC /*_hDc*/ ) {
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) {
		PlaceContextBar();
		UpdateStatusParts();
		return lsw::CMainWindow::Size( _wParam, _lWidth, _lHeight );
	}

	/**
	 * Handles WM_TIMER.
	 *
	 * \param _uiptrId The timer.
	 * \param _tpProc The callback.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId == MX_T_SEARCH ) {
			StepScan();
			return LSW_H_HANDLED;
		}
		if ( _uiptrId != MX_T_LIVE ) { return LSW_H_CONTINUE; }
		try {
			if ( !m_bLive || !m_ddDoc.Source() || !m_ddDoc.Source()->Live() ) {
				SetLive( false );
				return LSW_H_HANDLED;
			}
			const uint32_t ui32Refresh = m_ddDoc.RefreshLive();
			bool bChanged = ui32Refresh == CDisasmDocument::MX_R_ANALYSIS;
			ReadCpu();
			uint64_t ui64Pc = 0;
			bool bExact = false;
			const bool bPc = CurrentInstruction( ui64Pc, bExact );
			if ( bPc ) { bChanged = m_ddDoc.EnsureCode( ui64Pc, bExact ) || bChanged; }
			if ( bChanged ) { DocumentChanged(); }
			else if ( ui32Refresh == CDisasmDocument::MX_R_BYTES ) {
				if ( m_pdlvListing ) { m_pdlvListing->Refresh(); }
				UpdateCaretPanes();
			}
			if ( m_bFollowPc && bPc && m_pdlvListing && m_ddDoc.LineOf( ui64Pc ) != SIZE_MAX ) {
				if ( m_ddDoc.LineOf( m_pdlvListing->CaretAddress() ) != m_ddDoc.LineOf( ui64Pc ) ) {
					m_pdlvListing->SetCaretAddress( ui64Pc, false );
					UpdateCaretPanes();
				}
			}
			if ( m_pdlvListing && m_pdlvListing->Wnd() ) { ::InvalidateRect( m_pdlvListing->Wnd(), NULL, FALSE ); }
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_INITMENUPOPUP.
	 *
	 * \param _hMenu The menu.
	 * \param _wPos The position of the menu.
	 * \param _bIsWindowMenu TRUE for the window menu.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::InitMenuPopup( HMENU _hMenu, WORD /*_wPos*/, BOOL _bIsWindowMenu ) {
		if ( _bIsWindowMenu ) { return LSW_H_CONTINUE; }
		const bool bSource = m_ddDoc.Source() != nullptr;
		const bool bCode = bSource && m_ddDoc.IsCodeSpace();
		const bool bLiveSource = bSource && m_ddDoc.Source()->Live();
		const bool bCaret = m_pdlvListing && m_pdlvListing->HasCaret();
		uint64_t ui64Target = 0;
		auto fCheck = [&]( UINT _uiId, bool _bCheck ) { ::CheckMenuItem( _hMenu, _uiId, MF_BYCOMMAND | (_bCheck ? MF_CHECKED : MF_UNCHECKED) ); };
		auto fEnable = [&]( UINT _uiId, bool _bEnable ) { ::EnableMenuItem( _hMenu, _uiId, MF_BYCOMMAND | (_bEnable ? MF_ENABLED : MF_GRAYED) ); };
		fCheck( CDisassemblerLayout::MX_M_VIEW_WORKSPACE, m_pddDocks[MX_D_WORKSPACE] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_INSPECTOR, m_pddDocks[MX_D_INSPECTOR] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_REGISTERS, m_pddDocks[MX_D_REGISTERS] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_XREFS, m_pddDocks[MX_D_XREFS] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_FLOW, m_pddDocks[MX_D_FLOW] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_LOWERCASE, (m_ddDoc.Options() & CDisasmDocument::MX_O_LOWERCASE) != 0 );
		fCheck( CDisassemblerLayout::MX_M_VIEW_HARDWARE_NAMES, (m_ddDoc.Options() & CDisasmDocument::MX_O_HARDWARE_NAMES) != 0 );
		fCheck( CDisassemblerLayout::MX_M_VIEW_ARROWS, m_bArrows );
		fCheck( CDisassemblerLayout::MX_M_VIEW_BYTES, m_bShowBytes );
		fCheck( CDisassemblerLayout::MX_M_VIEW_STACK, m_bShowStack );
		fCheck( CDisassemblerLayout::MX_M_VIEW_OVERVIEW, m_bOverview );
		fCheck( CDisassemblerLayout::MX_M_VIEW_CALLS, m_pddDocks[MX_D_CALLS] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_CALLTREE, m_pddDocks[MX_D_CALLTREE] != nullptr );
		for ( size_t I = 0; I < MX_D_TABLES; ++I ) { fCheck( UINT( CDisassemblerLayout::MX_M_VIEW_NAMES + I ), m_pddDocks[MX_D_FIRST_TABLE+I] != nullptr ); }
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_JUMP, bSource );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_HISTORY, !m_vBack.empty() || !m_vForward.empty() );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_NEXT_USE, bCaret && !m_wsHighlight.empty() );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_PREV_USE, bCaret && !m_wsHighlight.empty() );
		{
			const bool bPatchable = bSource && m_ddDoc.PatchTarget() != CDisasmSource::MX_PT_NONE;
			uint64_t ui64First = 0, ui64End = 0;
			const bool bSpan = bCaret && m_pdlvListing->SelectedSpan( ui64First, ui64End );
			const bool bAnyPatch = !m_ddDoc.Patches().Patches().empty();
			fEnable( CDisassemblerLayout::MX_M_EDIT_ASSEMBLE, bPatchable && bCaret && m_ddDoc.CanAssemble() );
			fEnable( CDisassemblerLayout::MX_M_EDIT_BYTES, bPatchable && bCaret );
			fEnable( CDisassemblerLayout::MX_M_EDIT_NOP, bPatchable && bSpan && m_ddDoc.CanAssemble() );
			fEnable( CDisassemblerLayout::MX_M_EDIT_REVERT, bSpan && bAnyPatch && m_ddDoc.Patched( ui64First, size_t( std::min<uint64_t>( ui64End - ui64First, 0x10000 ) ) ) );
			fEnable( CDisassemblerLayout::MX_M_EDIT_REVERT_ALL, bAnyPatch );
			fEnable( CDisassemblerLayout::MX_M_FILE_SAVE_PATCHED, bSource && m_ddDoc.Source()->FileImage() != nullptr );
			fEnable( CDisassemblerLayout::MX_M_FILE_EXPORT_PATCHES, bAnyPatch );
			fEnable( CDisassemblerLayout::MX_M_FILE_IMPORT_PATCHES, bPatchable );
			fEnable( CDisassemblerLayout::MX_M_FILE_EXPORT, bSource && m_ddDoc.Arch() != nullptr );
			fEnable( CDisassemblerLayout::MX_M_EDIT_EXPORT_SELECTION, bSpan && m_ddDoc.Arch() != nullptr );
		}
		fEnable( CDisassemblerLayout::MX_M_SEARCH_FIND, bSource );
		fEnable( CDisassemblerLayout::MX_M_SEARCH_BYTES, bSource );
		fEnable( CDisassemblerLayout::MX_M_SEARCH_TEXT, bSource );
		fEnable( CDisassemblerLayout::MX_M_SEARCH_NEXT, bSource && m_bQuery );
		fEnable( CDisassemblerLayout::MX_M_SEARCH_PREVIOUS, bSource && m_bQuery && !m_qQuery.bFindAll );
		fEnable( CDisassemblerLayout::MX_M_SEARCH_STOP, m_bScanning );
		fCheck( CDisassemblerLayout::MX_M_ANALYZE_UNDOCUMENTED, (m_ddDoc.Options() & CDisasmDocument::MX_O_UNDOCUMENTED) != 0 );
		fCheck( CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC, m_bLive );
		fCheck( CDisassemblerLayout::MX_M_ANALYZE_FOLLOW_PC, m_bFollowPc );
		fEnable( CDisassemblerLayout::MX_M_FILE_CLOSE, true );
		fEnable( CDisassemblerLayout::MX_M_EDIT_COPY, bCaret );
		fEnable( CDisassemblerLayout::MX_M_EDIT_COPY_ADDRESS, bCaret );
		fEnable( CDisassemblerLayout::MX_M_EDIT_COPY_FUNCTION, bCaret && m_ddDoc.Analysis().FunctionAt( m_pdlvListing->CaretAddress() ) != CDisasmAnalysis::MX_AV_NO_FUNCTION );
		fEnable( CDisassemblerLayout::MX_M_EDIT_COPY_LS_CODE, bCaret && m_ddDoc.Arch() && m_ddDoc.Arch()->Lifter() && m_ddDoc.Analysis().FunctionAt( m_pdlvListing->CaretAddress() ) != CDisasmAnalysis::MX_AV_NO_FUNCTION );
		fEnable( CDisassemblerLayout::MX_M_EDIT_RENAME, bCaret );
		fEnable( CDisassemblerLayout::MX_M_EDIT_COMMENT, bCaret );
		uint8_t ui8FmtOp = 0;
		uint64_t ui64FmtValue = 0;
		uint32_t ui32FmtBits = 0;
		const bool bOperand = bCaret && m_ddDoc.FormattableOperand( m_pdlvListing->CaretAddress(), ui8FmtOp, ui64FmtValue, ui32FmtBits );
		const bool bData = bCaret && bSource && !(m_ddDoc.Analysis().Flags( m_pdlvListing->CaretAddress() ) & (CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_CODE_START));
		uint64_t ui64DefStart = 0;
		CDisasmDocument::MX_DATA_DEF ddDef;
		const bool bDefined = bCaret && m_ddDoc.DataDefAt( m_pdlvListing->CaretAddress(), ui64DefStart, ddDef );
		for ( UINT uiId = CDisassemblerLayout::MX_M_OPERAND_DEFAULT; uiId <= CDisassemblerLayout::MX_M_OPERAND_ENUM; ++uiId ) { fEnable( uiId, bOperand ); }
		if ( bOperand && ui32FmtBits < 16 ) { fEnable( CDisassemblerLayout::MX_M_OPERAND_OFFSET, false ); }
		for ( UINT uiId = CDisassemblerLayout::MX_M_DATA_BYTE; uiId <= CDisassemblerLayout::MX_M_DATA_ARRAY; ++uiId ) { fEnable( uiId, bData ); }
		fEnable( CDisassemblerLayout::MX_M_DATA_UNDEFINE, bDefined );
		fEnable( CDisassemblerLayout::MX_M_EDIT_ENUMS, true );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_GOTO, bSource );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_BACK, !m_vBack.empty() );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_FORWARD, !m_vForward.empty() );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_FOLLOW, bCaret && m_pdlvListing->CaretTarget( ui64Target ) );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_XREFS, bCaret );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_NEXT_FUNCTION, bCode );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_PREV_FUNCTION, bCode );
		bool bEntries[3] = {};
		for ( const auto & eEntry : m_ddDoc.Analysis().Entries() ) {
			if ( eEntry.ui8Kind < 3 ) { bEntries[eEntry.ui8Kind] = true; }
		}
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_RESET, bCode && bEntries[CDisasmAnalysis::MX_EK_RESET] );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_NMI, bCode && bEntries[CDisasmAnalysis::MX_EK_NMI] );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_IRQ, bCode && bEntries[CDisasmAnalysis::MX_EK_IRQ] );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_PC, bLiveSource );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_AGAIN, bSource );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_CODE, bCode && bCaret );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_DATA, bCode && bCaret );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_FUNCTION, bCode && bCaret );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_UNDEFINE, bCode && bCaret );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_SWITCH_MODE, bCode && bCaret && m_ddDoc.Analysis().HasModes() );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC, bLiveSource );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_FOLLOW_PC, bLiveSource );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles TBN_GETINFOTIPW: supplies the tooltips of the toolbar buttons.
	 *
	 * \param _pgitTip The notification data.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::TbnGetInfoTip( LPNMTBGETINFOTIPW _pgitTip ) {
		if ( !_pgitTip || !_pgitTip->pszText || _pgitTip->cchTextMax <= 0 ) { return LSW_H_CONTINUE; }
		try {
			CSecureWString swsTip;
			switch ( _pgitTip->iItem ) {
				case CDisassemblerLayout::MX_M_FILE_OPEN : { swsTip = _DEC_WS_1564310D_Open_File__Ctrl_O_; break; }
				case CDisassemblerLayout::MX_M_FILE_PROCESS : { swsTip = _DEC_WS_F7DA617F_Disassemble_the_Process_MHS_X_Is_Attached_To__Ctrl_Shift_P_; break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_BACK : { swsTip = _DEC_WS_C97F70D1_Back__Esc_or_Alt_Left___the_arrow_lists_the_history__Ctrl_H_; break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_FORWARD : { swsTip = _DEC_WS_847DAB2B_Forward__Alt_Right___the_arrow_lists_the_history__Ctrl_H_; break; }
				case CDisassemblerLayout::MX_M_NAVIGATE_GOTO : { swsTip = _DEC_WS_C4CD2E9E_Go_To_Address__Symbol__or_Expression__G_or_Ctrl_G_; break; }
				case CDisassemblerLayout::MX_M_ANALYZE_AGAIN : { swsTip = _DEC_WS_2B20D09A_Analyze_Again__F5_; break; }
				case CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC : { swsTip = _DEC_WS_618D7AF1_Live_Sync_with_the_Emulator__F9_; break; }
				case CDisassemblerLayout::MX_M_EDIT_COPY : { swsTip = _DEC_WS_C61482AD_Copy_Lines__Ctrl_C_; break; }
				case CDisassemblerLayout::MX_M_VIEW_WORKSPACE : { swsTip = _DEC_WS_0DA21B25_Workspace__Ctrl_1_; break; }
				case CDisassemblerLayout::MX_M_VIEW_INSPECTOR : { swsTip = _DEC_WS_45F321C1_Instruction_Inspector__Ctrl_2_; break; }
				case CDisassemblerLayout::MX_M_VIEW_REGISTERS : { swsTip = _DEC_WS_5BCD2E4D_Registers__Ctrl_3_; break; }
				case CDisassemblerLayout::MX_M_VIEW_XREFS : { swsTip = _DEC_WS_0EDD6850_Cross_References__Ctrl_4_; break; }
				case CDisassemblerLayout::MX_M_VIEW_FLOW : { swsTip = _DEC_WS_E11F25CB_Control_Flow__Ctrl_5_; break; }
				default : { return LSW_H_CONTINUE; }
			}
			::wcsncpy_s( _pgitTip->pszText, static_cast<size_t>(_pgitTip->cchTextMax), swsTip.c_str(), _TRUNCATE );
			return LSW_H_HANDLED;
		}
		catch ( ... ) { return LSW_H_CONTINUE; }
	}

	/**
	 * Gets the part of the client area left for the splitter.
	 *
	 * \param _pwChild The child asking.
	 * \return Returns the rectangle.
	 **/
	const LSW_RECT CDisassemblerWindow::VirtualClientRect( const CWidget * _pwChild ) const {
		LSW_RECT rTemp = ClientRect( this );
		const CRebar * prRebar = static_cast<const CRebar *>(FindChild( CDisassemblerLayout::MX_W_REBAR0 ));
		if ( prRebar ) { rTemp.top += prRebar->ClientRect( this ).Height(); }
		const CStatusBar * psbStatus = StatusBar();
		if ( psbStatus ) { rTemp.bottom -= psbStatus->ClientRect( this ).Height(); }
		if ( m_pdcbContext && _pwChild != m_pdcbContext ) { rTemp.top += CDisasmContextBar::PreferredHeight(); }
		if ( m_pdobOverview && m_bOverview && _pwChild != m_pdobOverview && _pwChild != m_pdcbContext ) { rTemp.top += CDisasmOverviewBar::PreferredHeight(); }
		if ( rTemp.bottom < rTemp.top ) { rTemp.bottom = rTemp.top; }
		return rTemp;
	}

	/**
	 * Informs the window that a child was removed.
	 *
	 * \param _pwChild The child.
	 **/
	void CDisassemblerWindow::ChildWasRemoved( const CWidget * _pwChild ) {
		if ( m_pdcbContext && static_cast<const CWidget *>(m_pdcbContext) == _pwChild ) { m_pdcbContext = nullptr; }
		if ( m_pdlvListing && static_cast<const CWidget *>(m_pdlvListing) == _pwChild ) { m_pdlvListing = nullptr; }
		if ( m_pdwpWorkspace && static_cast<const CWidget *>(m_pdwpWorkspace) == _pwChild ) { m_pdwpWorkspace = nullptr; }
		if ( m_pdipInspector && static_cast<const CWidget *>(m_pdipInspector) == _pwChild ) { m_pdipInspector = nullptr; }
		if ( m_pdrpRegisters && static_cast<const CWidget *>(m_pdrpRegisters) == _pwChild ) { m_pdrpRegisters = nullptr; }
		if ( m_pdxpXrefs && static_cast<const CWidget *>(m_pdxpXrefs) == _pwChild ) { m_pdxpXrefs = nullptr; }
		if ( m_pdfpFlow && static_cast<const CWidget *>(m_pdfpFlow) == _pwChild ) { m_pdfpFlow = nullptr; }
		if ( m_pdfpCalls && static_cast<const CWidget *>(m_pdfpCalls) == _pwChild ) { m_pdfpCalls = nullptr; }
		if ( m_pdctTree && static_cast<const CWidget *>(m_pdctTree) == _pwChild ) { m_pdctTree = nullptr; }
		if ( m_pdobOverview && static_cast<const CWidget *>(m_pdobOverview) == _pwChild ) { m_pdobOverview = nullptr; }
		for ( size_t I = 0; I < MX_D_TABLES; ++I ) {
			if ( m_pdtpTables[I] && static_cast<const CWidget *>(m_pdtpTables[I]) == _pwChild ) { m_pdtpTables[I] = nullptr; }
		}
		for ( size_t I = 0; I < MX_D_TOTAL; ++I ) {
			if ( m_pddDocks[I] && static_cast<const CWidget *>(m_pddDocks[I]) == _pwChild ) {
				m_pddDocks[I] = nullptr;
				switch ( I ) {
					case MX_D_WORKSPACE : { m_pdwpWorkspace = nullptr; break; }
					case MX_D_INSPECTOR : { m_pdipInspector = nullptr; break; }
					case MX_D_REGISTERS : { m_pdrpRegisters = nullptr; break; }
					case MX_D_XREFS : { m_pdxpXrefs = nullptr; break; }
					case MX_D_FLOW : { m_pdfpFlow = nullptr; break; }
					case MX_D_CALLS : { m_pdfpCalls = nullptr; break; }
					case MX_D_CALLTREE : { m_pdctTree = nullptr; break; }
					default : {
						if ( I >= MX_D_FIRST_TABLE && I < MX_D_FIRST_TABLE + MX_D_TABLES ) { m_pdtpTables[I-MX_D_FIRST_TABLE] = nullptr; }
					}
				}
				UpdateToolbar();
			}
		}
		lsw::CMainWindow::ChildWasRemoved( _pwChild );
	}

	/**
	 * Shows an address in the listing.
	 *
	 * \param _ui64Address The address.
	 * \param _bRecord If true, the address is added to the navigation history.
	 **/
	void CDisassemblerWindow::GoTo( uint64_t _ui64Address, bool _bRecord ) {
		if ( !m_pdlvListing || !m_ddDoc.Source() ) { return; }
		try {
			if ( m_ddDoc.LineOf( _ui64Address ) == SIZE_MAX ) {
				const size_t sSpace = m_ddDoc.SpaceOf( _ui64Address );
				CDisasmSource::MX_SPACE sInfo;
				if ( sSpace != SIZE_MAX && sSpace != m_ddDoc.SpaceIndex() && m_ddDoc.Source()->Space( sSpace, sInfo ) && (sInfo.ui32Flags & CDisasmSource::MX_SF_CODE) ) {
					if ( _bRecord && m_pdlvListing->HasCaret() ) {
						if ( m_vBack.size() >= 512 ) { m_vBack.erase( m_vBack.begin() ); }
						m_vBack.push_back( CurrentPlace() );
						m_vForward.clear();
					}
					m_ddDoc.SetSpace( sSpace );
					ReadCpu();
					DocumentChanged();
					if ( m_ddDoc.LineOf( _ui64Address ) != SIZE_MAX ) {
						m_pdlvListing->SetCaretAddress( _ui64Address, true );
						m_swsMessage.clear();
						UpdateCaretPanes();
						UpdateToolbar();
						FocusListing();
						return;
					}
				}
				CSecureWString swsMsg = m_ddDoc.AddressText( _ui64Address, true );
				swsMsg += CSecureWString( _DEC_WS_054B9A75__is_not_in_this_address_space_ );
				ViewStatus( swsMsg, true );
				return;
			}
			if ( _bRecord && m_pdlvListing->HasCaret() ) {
				if ( m_vBack.size() >= 512 ) { m_vBack.erase( m_vBack.begin() ); }
				m_vBack.push_back( CurrentPlace() );
				m_vForward.clear();
			}
		}
		catch ( ... ) {}
		m_pdlvListing->SetCaretAddress( _ui64Address, true );
		m_swsMessage.clear();
		UpdateCaretPanes();
		UpdateToolbar();
		FocusListing();
	}

	/**
	 * Informs the window that the caret of the listing moved.
	 *
	 * \param _ui64Address The address of the caret.
	 **/
	void CDisassemblerWindow::CaretMoved( uint64_t /*_ui64Address*/ ) {
		m_swsMessage.clear();
		UpdateCaretPanes();
		UpdateToolbar();
	}

	/**
	 * Shows text in the status bar.
	 *
	 * \param _swsText The text.
	 * \param _bWarning If true, the text is a warning.
	 **/
	void CDisassemblerWindow::ViewStatus( const CSecureWString &_swsText, bool _bWarning ) {
		m_swsMessage = _swsText;
		m_bMessageWarning = _bWarning;
		if ( _bWarning ) { ::MessageBeep( MB_ICONWARNING ); }
		UpdateStatus();
	}

	/**
	 * Gets the address of the instruction the CPU of the space being viewed is executing (when live): where the instruction starts
	 *	if the emulator says so, otherwise PC (which can be in the middle of an instruction).
	 *
	 * \param _ui64Address Receives the address.
	 * \param _bExact Receives true if the address is known to be the start of the instruction.
	 * \return Returns true if the address is known.
	 **/
	bool CDisassemblerWindow::CurrentInstruction( uint64_t &_ui64Address, bool &_bExact ) const {
		_bExact = false;
		if ( !m_bHaveCpu ) { return false; }
		return m_cCpu.CurrentInstruction( _ui64Address, _bExact );
	}

	/**
	 * Views another space.
	 *
	 * \param _sSpace The index of the space.
	 **/
	void CDisassemblerWindow::SpaceChosen( size_t _sSpace ) {
		if ( !m_ddDoc.Source() || _sSpace == m_ddDoc.SpaceIndex() ) { return; }
		if ( m_pdlvListing && m_pdlvListing->HasCaret() ) {
			m_vBack.push_back( CurrentPlace() );
			m_vForward.clear();
		}
		m_ddDoc.SetSpace( _sSpace );
		ReadCpu();
		DocumentChanged();
		FocusListing();
	}

	/**
	 * Selects a bank.
	 *
	 * \param _ui32Bank The bank.
	 **/
	void CDisassemblerWindow::BankChosen( uint32_t _ui32Bank ) {
		if ( !m_ddDoc.Source() ) { return; }
		m_ddDoc.SetBank( _ui32Bank );
		DocumentChanged();
	}

	/**
	 * Goes to an address, symbol, or expression typed by the user.
	 *
	 * \param _wsText The text.
	 * \return Returns true if the text named an address.
	 **/
	bool CDisassemblerWindow::GoToText( const std::wstring &_wsText ) {
		uint64_t ui64Address = 0;
		std::wstring wsTrimmed;
		for ( wchar_t wcC : _wsText ) {
			if ( wcC != L' ' && wcC != L'\t' ) { wsTrimmed.push_back( wchar_t( ::towupper( wcC ) ) ); }
		}
		if ( wsTrimmed.size() == 2 && wsTrimmed[0] == L'P' && wsTrimmed[1] == L'C' ) {
			ReadCpu();
			bool bExact = false;
			if ( !CurrentInstruction( ui64Address, bExact ) ) {
				ViewStatus( _DEC_WS_6B7857FB_The_program_counter_is_known_only_while_disassembling_a_running_emulator_, true );
				return false;
			}
			if ( m_ddDoc.EnsureCode( ui64Address, bExact ) ) { DocumentChanged(); }
			GoTo( ui64Address, true );
			return true;
		}
		if ( m_ddDoc.Source() && m_ddDoc.Source()->Live() ) { ReadCpu(); }
		if ( !m_ddDoc.ParseAddress( _wsText, ui64Address, m_bHaveCpu ? &m_cCpu : nullptr, true ) ) {
			try {
				CSecureWString swsMsg = _DEC_WS_8ADCDA4F_Not_an_address__symbol__or_expression_of_this_space__;
				swsMsg += _wsText;
				ViewStatus( swsMsg, true );
			}
			catch ( ... ) {}
			return false;
		}
		GoTo( ui64Address, true );
		return true;
	}

	/**
	 * Sets the label at an address.
	 *
	 * \param _ui64Address The address.
	 * \param _swsName The label (empty to remove).
	 **/
	void CDisassemblerWindow::LabelEdited( uint64_t _ui64Address, const CSecureWString &_swsName ) {
		if ( !m_ddDoc.SetUserLabel( _ui64Address, _swsName ) ) {
			ViewStatus( _DEC_WS_054BA7A6_Labels_start_with_a_letter________or____contain_only_letters__digits________and____and_must_be_unique_, true );
			return;
		}
		DocumentChanged();
	}

	/**
	 * Changes bytes of the space being viewed and shows the result.
	 *
	 * \param _ui64Address The first address.
	 * \param _vBytes The new bytes.
	 * \param _swsText What was written, for the list of changes.
	 * \return Returns a CDisasmDocument::MX_PATCH_RESULTS value.
	 **/
	uint32_t CDisassemblerWindow::ApplyPatch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText ) {
		try {
			const uint32_t ui32Ret = m_ddDoc.Patch( _ui64Address, _vBytes, _swsText );
			if ( ui32Ret == CDisasmDocument::MX_PR_OK || ui32Ret == CDisasmDocument::MX_PR_WRITE_FAILED ) {
				DocumentChanged();
				if ( m_pdlvListing ) { m_pdlvListing->SetCaretAddress( _ui64Address, false ); }
				if ( ui32Ret == CDisasmDocument::MX_PR_WRITE_FAILED ) { ViewStatus( _DEC_WS_9F35BE04_Only_part_of_the_bytes_could_be_written_, true ); }
				else if ( m_ddDoc.AnalysisStale() ) { ViewStatus( _DEC_WS_F0783DD6_Changed___References_can_be_out_of_date_until_the_code_is_analyzed_again__F5__, false ); }
				else if ( m_ddDoc.PatchTarget() == CDisasmSource::MX_PT_MEMORY ) { ViewStatus( _DEC_WS_48412CAA_Changed_in_memory_, false ); }
				else { ViewStatus( _DEC_WS_1A01E2A3_Changed___Save_Patched_File__Ctrl_S__writes_the_change_to_a_file_, false ); }
			}
			else if ( ui32Ret == CDisasmDocument::MX_PR_NOTHING ) { ViewStatus( _DEC_WS_C54674EF_The_bytes_are_the_same_as_the_bytes_already_there_, false ); }
			return ui32Ret;
		}
		catch ( ... ) { return CDisasmDocument::MX_PR_WRITE_FAILED; }
	}

	/**
	 * Puts back the bytes that changes replaced.
	 *
	 * \param _vIds The IDs of the changes.
	 * \return Returns the number of changes undone.
	 **/
	size_t CDisassemblerWindow::RevertPatches( const std::vector<uint32_t> &_vIds ) {
		size_t sDone = 0;
		for ( auto I = _vIds.size(); I--; ) {
			if ( m_ddDoc.RevertPatch( _vIds[I] ) ) { ++sDone; }
		}
		if ( sDone ) { DocumentChanged(); }
		if ( sDone != _vIds.size() ) { ViewStatus( _DEC_WS_03F8F628_Some_changes_could_not_be_undone__the_memory_could_not_be_written__, true ); }
		else if ( sDone == 1 ) { ViewStatus( _DEC_WS_6DE9C150_The_change_was_undone_, false ); }
		else if ( sDone ) { ViewStatus( _DEC_WS_2BFC2EB3_The_changes_were_undone_, false ); }
		return sDone;
	}

	/**
	 * Sets the comment at an address.
	 *
	 * \param _ui64Address The address.
	 * \param _swsText The comment (empty to remove).
	 **/
	void CDisassemblerWindow::CommentEdited( uint64_t _ui64Address, const CSecureWString &_swsText ) {
		m_ddDoc.SetUserComment( _ui64Address, _swsText );
		DocumentChanged();
	}

	/**
	 * Gives the keyboard focus to the listing.
	 **/
	void CDisassemblerWindow::FocusListing() {
		if ( m_pdlvListing && m_pdlvListing->Wnd() ) { ::SetFocus( m_pdlvListing->Wnd() ); }
	}

	/**
	 * Prepares to create the window.  Creates the window class if needed.
	 **/
	void CDisassemblerWindow::PrepareWindow() {
		if ( !m_aAtom ) {
			lsw::CWndClassEx wceEx;
			wceEx.SetInstance( lsw::CBase::GetThisHandle() );
			WCHAR szStr[23];
			mx::CUtilities::RandomString( szStr, std::size( szStr ) );
			wceEx.SetClassName( szStr );
			wceEx.SetBackgroundBrush( reinterpret_cast<HBRUSH>(CTLCOLOR_DLG + 1) );
			wceEx.SetWindPro( CWidget::WindowProc );
			m_aAtom = lsw::CBase::RegisterClassExW( wceEx.Obj() );
		}
	}

	/**
	 * Gets the splitter.
	 *
	 * \return Returns the splitter.
	 **/
	CMultiSplitter * CDisassemblerWindow::MultiSplitter() {
		return static_cast<CMultiSplitter *>(FindChild( CDisassemblerLayout::MX_W_MAIN_SPLITTER ));
	}

	/**
	 * Gets the status bar.
	 *
	 * \return Returns the status bar.
	 **/
	CStatusBar * CDisassemblerWindow::StatusBar() {
		return static_cast<CStatusBar *>(FindChild( CDisassemblerLayout::MX_W_STATUSBAR ));
	}

	/**
	 * Gets the status bar.
	 *
	 * \return Returns the status bar.
	 **/
	const CStatusBar * CDisassemblerWindow::StatusBar() const {
		return static_cast<const CStatusBar *>(FindChild( CDisassemblerLayout::MX_W_STATUSBAR ));
	}

	/**
	 * Shows a dock, creating it if needed.
	 *
	 * \param _sDock The MX_DOCKS value.
	 **/
	void CDisassemblerWindow::ShowDock( size_t _sDock ) {
		if ( _sDock >= MX_D_TOTAL ) { return; }
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( !pmsSplitter ) { return; }
		if ( m_pddDocks[_sDock] ) {
			CDisasmDock * pddDock = m_pddDocks[_sDock];
			if ( pmsSplitter->IsAttached( pddDock ) ) {
				pmsSplitter->SelectDocked( pddDock );
				pmsSplitter->ForceSizeUpdate();
			}
			else if ( pddDock->DockedInto() || !pddDock->Wnd() || !::IsWindowVisible( pddDock->Wnd() ) ) {
				if ( !DockAtDefault( _sDock, pddDock ) ) { pddDock->Float( nullptr ); }
			}
			pddDock->SetVisible( TRUE );
			pddDock->PlaceContent();
			return;
		}
		try {
			CSecureWString swsTitle;
			int iW = 300, iH = 220;
			WORD wDockId = 0, wPanelId = 0;
			switch ( _sDock ) {
				case MX_D_WORKSPACE : { swsTitle = _DEC_WS_0F6582BA_Workspace; iW = 270; iH = 400; wDockId = CDisassemblerLayout::MX_W_DOCK_WORKSPACE; wPanelId = CDisassemblerLayout::MX_W_PANEL_WORKSPACE; break; }
				case MX_D_INSPECTOR : { swsTitle = _DEC_WS_1D24A4E1_Instruction_Inspector; iW = 320; iH = 420; wDockId = CDisassemblerLayout::MX_W_DOCK_INSPECTOR; wPanelId = CDisassemblerLayout::MX_W_PANEL_INSPECTOR; break; }
				case MX_D_REGISTERS : { swsTitle = _DEC_WS_837A6095_Registers; iW = 320; iH = 210; wDockId = CDisassemblerLayout::MX_W_DOCK_REGISTERS; wPanelId = CDisassemblerLayout::MX_W_PANEL_REGISTERS; break; }
				case MX_D_XREFS : { swsTitle = _DEC_WS_7E21D31C_Cross_References; iW = 640; iH = 200; wDockId = CDisassemblerLayout::MX_W_DOCK_XREFS; wPanelId = CDisassemblerLayout::MX_W_PANEL_XREFS; break; }
				case MX_D_FLOW : { swsTitle = _DEC_WS_63AF8B1D_Control_Flow; iW = 360; iH = 260; wDockId = CDisassemblerLayout::MX_W_DOCK_FLOW; wPanelId = CDisassemblerLayout::MX_W_PANEL_FLOW; break; }
				case MX_D_NAMES : { swsTitle = _DEC_WS_33F26644_Names; iW = 560; iH = 240; wDockId = CDisassemblerLayout::MX_W_DOCK_NAMES; wPanelId = CDisassemblerLayout::MX_W_PANEL_NAMES; break; }
				case MX_D_IMPORTS : { swsTitle = _DEC_WS_B728D480_Imports; iW = 560; iH = 240; wDockId = CDisassemblerLayout::MX_W_DOCK_IMPORTS; wPanelId = CDisassemblerLayout::MX_W_PANEL_IMPORTS; break; }
				case MX_D_EXPORTS : { swsTitle = _DEC_WS_23932DDC_Exports; iW = 560; iH = 240; wDockId = CDisassemblerLayout::MX_W_DOCK_EXPORTS; wPanelId = CDisassemblerLayout::MX_W_PANEL_EXPORTS; break; }
				case MX_D_SEGMENTS : { swsTitle = _DEC_WS_DFB8B97F_Segments; iW = 640; iH = 240; wDockId = CDisassemblerLayout::MX_W_DOCK_SEGMENTS; wPanelId = CDisassemblerLayout::MX_W_PANEL_SEGMENTS; break; }
				case MX_D_STRINGS : { swsTitle = _DEC_WS_7B275369_Strings; iW = 640; iH = 240; wDockId = CDisassemblerLayout::MX_W_DOCK_STRINGS; wPanelId = CDisassemblerLayout::MX_W_PANEL_STRINGS; break; }
				case MX_D_CALLS : { swsTitle = _DEC_WS_1F470AA4_Call_Graph; iW = 640; iH = 300; wDockId = CDisassemblerLayout::MX_W_DOCK_CALLS; wPanelId = CDisassemblerLayout::MX_W_PANEL_CALLS; break; }
				case MX_D_CALLTREE : { swsTitle = _DEC_WS_8388E3FB_Callers_and_Callees; iW = 560; iH = 260; wDockId = CDisassemblerLayout::MX_W_DOCK_CALLTREE; wPanelId = CDisassemblerLayout::MX_W_PANEL_CALLTREE; break; }
				case MX_D_PATCHES : { swsTitle = _DEC_WS_CF92D128_Patches; iW = 640; iH = 220; wDockId = CDisassemblerLayout::MX_W_DOCK_PATCHES; wPanelId = CDisassemblerLayout::MX_W_PANEL_PATCHES; break; }
				default : { swsTitle = _DEC_WS_65DBC9F6_Search_Results; iW = 640; iH = 240; wDockId = CDisassemblerLayout::MX_W_DOCK_RESULTS; wPanelId = CDisassemblerLayout::MX_W_PANEL_RESULTS; break; }
			}
			CDisasmDock * pddDock = static_cast<CDisasmDock *>(CDisassemblerLayout::CreateDock( pmsSplitter, wDockId, swsTitle, DWORD( CPeControl::Scale( iW ) ), DWORD( CPeControl::Scale( iH ) ) ));
			if ( !pddDock ) { return; }
			m_pddDocks[_sDock] = pddDock;
			pddDock->SetPreferredSize( CPeControl::Scale( iW ), CPeControl::Scale( iH ) );
			CDisasmPanel * pdpPanel = nullptr;
			switch ( _sDock ) {
				case MX_D_WORKSPACE : { pdpPanel = m_pdwpWorkspace = new( std::nothrow ) CDisasmWorkspacePanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_CLIPCHILDREN | WS_TABSTOP ), pddDock ); break; }
				case MX_D_INSPECTOR : { pdpPanel = m_pdipInspector = new( std::nothrow ) CDisasmInspectorPanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_CLIPCHILDREN ), pddDock ); break; }
				case MX_D_REGISTERS : { pdpPanel = m_pdrpRegisters = new( std::nothrow ) CDisasmRegistersPanel( CPeControl::ChildLayout( wPanelId, 0 ), pddDock ); break; }
				case MX_D_XREFS : { pdpPanel = m_pdxpXrefs = new( std::nothrow ) CDisasmXrefPanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_TABSTOP ), pddDock ); break; }
				case MX_D_FLOW : { pdpPanel = m_pdfpFlow = new( std::nothrow ) CDisasmFlowPanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_HSCROLL | WS_TABSTOP ), pddDock ); break; }
				case MX_D_CALLS : {
					pdpPanel = m_pdfpCalls = new( std::nothrow ) CDisasmFlowPanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_HSCROLL | WS_TABSTOP ), pddDock );
					if ( m_pdfpCalls ) { m_pdfpCalls->SetMode( CDisasmFlowPanel::MX_FM_CALLS ); }
					break;
				}
				case MX_D_CALLTREE : { pdpPanel = m_pdctTree = new( std::nothrow ) CDisasmCallTreePanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_TABSTOP ), pddDock ); break; }
				default : {
					CDisasmTablePanel * pdtpTable = new( std::nothrow ) CDisasmTablePanel( CPeControl::ChildLayout( wPanelId, WS_VSCROLL | WS_CLIPCHILDREN | WS_TABSTOP ), pddDock );
					m_pdtpTables[_sDock-MX_D_FIRST_TABLE] = pdtpTable;
					pdpPanel = pdtpTable;
					break;
				}
			}
			if ( pdpPanel ) {
				pdpPanel->SetHost( this );
				pddDock->SetContent( pdpPanel );
			}
			pddDock->AddDockTarget( pmsSplitter );
			if ( !DockAtDefault( _sDock, pddDock ) ) { pddDock->Float( nullptr ); }
			pddDock->PlaceContent();
			if ( m_pdwpWorkspace && _sDock == MX_D_WORKSPACE ) {
				m_pdwpWorkspace->SetSourceInfo( m_swsSourceTitle, m_swsSourceDetails );
				m_pdwpWorkspace->Update( true );
			}
			if ( m_pdrpRegisters && _sDock == MX_D_REGISTERS ) { m_pdrpRegisters->SetCpu( m_cCpu, m_ddDoc.Source() && m_ddDoc.Source()->Processors() ); }
			if ( CDisasmTablePanel * pdtpTable = TablePanel( _sDock ) ) { pdtpTable->SetKind( uint8_t( CDisasmTablePanel::MX_TK_NAMES + (_sDock - MX_D_FIRST_TABLE) ) ); }
			UpdateCaretPanes();
		}
		catch ( ... ) {}
		UpdateToolbar();
	}

	/**
	 * Determines whether a pane is best seen wide (tables, graphs, and lists with many columns) rather than tall and thin.  Wide panes
	 *	share the tabs under the listing with the Cross References pane; thin panes go beside them.
	 *
	 * \param _sDock The MX_DOCKS value.
	 * \return Returns true if the pane is wide.
	 **/
	bool CDisassemblerWindow::IsWideDock( size_t _sDock ) {
		switch ( _sDock ) {
			case MX_D_WORKSPACE : {}		MX_FALLTHROUGH
			case MX_D_INSPECTOR : {}		MX_FALLTHROUGH
			case MX_D_REGISTERS : {}		MX_FALLTHROUGH
			case MX_D_FLOW : { return false; }
			default : { return _sDock < MX_D_TOTAL; }
		}
	}

	/**
	 * Docks a pane where it goes by default: the Workspace at the left, the Instruction Inspector and the Registers at the right, the
	 *	Cross References under the listing, the Control Flow to the right of the Cross References, and every other (wide) pane in a
	 *	tab beside the Cross References or another wide pane.
	 *
	 * \param _sDock The MX_DOCKS value.
	 * \param _pddDock The dock of the pane.
	 * \return Returns true if the pane was docked.
	 **/
	bool CDisassemblerWindow::DockAtDefault( size_t _sDock, CDisasmDock * _pddDock ) {
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( !pmsSplitter || !_pddDock || _sDock >= MX_D_TOTAL ) { return false; }
		DWORD dwCell = 0;
		bool bDocked = false;
		auto fCellOf = [&]( size_t _sOther, DWORD &_dwCell ) {
			return _sOther != _sDock && m_pddDocks[_sOther] && m_pddDocks[_sOther] != _pddDock && pmsSplitter->IsAttached( m_pddDocks[_sOther] ) &&
				pmsSplitter->CellIdOf( m_pddDocks[_sOther], _dwCell );
		};
		auto fUnderListing = [&]() {
			if ( m_pdlvListing && pmsSplitter->CellIdOf( m_pdlvListing, dwCell ) ) {
				if ( _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_BOTTOM, dwCell ) ) { return true; }
			}
			return _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_BOTTOM, pmsSplitter->RootId() );
		};
		switch ( _sDock ) {
			case MX_D_WORKSPACE : { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_LEFT, pmsSplitter->RootId() ); break; }
			case MX_D_INSPECTOR : { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_RIGHT, pmsSplitter->RootId() ); break; }
			case MX_D_REGISTERS : {
				if ( fCellOf( MX_D_INSPECTOR, dwCell ) ) { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_BOTTOM, dwCell ); }
				if ( !bDocked ) { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_RIGHT, pmsSplitter->RootId() ); }
				break;
			}
			case MX_D_FLOW : {
				const size_t sNear[] = { MX_D_XREFS, MX_D_CALLS, MX_D_CALLTREE, MX_D_NAMES, MX_D_IMPORTS, MX_D_EXPORTS, MX_D_SEGMENTS, MX_D_STRINGS, MX_D_RESULTS, MX_D_PATCHES };
				for ( size_t I = 0; I < std::size( sNear ) && !bDocked; ++I ) {
					if ( fCellOf( sNear[I], dwCell ) ) { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_RIGHT, dwCell ); }
				}
				if ( !bDocked ) { bDocked = fUnderListing(); }
				break;
			}
			case MX_D_XREFS : {
				const size_t sNear[] = { MX_D_CALLS, MX_D_CALLTREE, MX_D_NAMES, MX_D_IMPORTS, MX_D_EXPORTS, MX_D_SEGMENTS, MX_D_STRINGS, MX_D_RESULTS, MX_D_PATCHES };
				for ( size_t I = 0; I < std::size( sNear ) && !bDocked; ++I ) {
					if ( fCellOf( sNear[I], dwCell ) ) { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_TAB, dwCell ); }
				}
				if ( !bDocked ) { bDocked = fUnderListing(); }
				break;
			}
			default : {
				const size_t sNear[] = { MX_D_XREFS, MX_D_CALLS, MX_D_CALLTREE, MX_D_NAMES, MX_D_IMPORTS, MX_D_EXPORTS, MX_D_SEGMENTS, MX_D_STRINGS, MX_D_RESULTS, MX_D_PATCHES };
				for ( size_t I = 0; I < std::size( sNear ) && !bDocked; ++I ) {
					if ( fCellOf( sNear[I], dwCell ) ) { bDocked = _pddDock->DockTo( pmsSplitter, CDockTarget::LSW_AT_TAB, dwCell ); }
				}
				if ( !bDocked ) { bDocked = fUnderListing(); }
				break;
			}
		}
		if ( bDocked && IsWideDock( _sDock ) && pmsSplitter->IsAttached( _pddDock ) ) { pmsSplitter->SelectDocked( _pddDock ); }
		pmsSplitter->ForceSizeUpdate();
		return bDocked;
	}

	/**
	 * Hides a dock (destroys it) or shows it.
	 *
	 * \param _sDock The MX_DOCKS value.
	 **/
	void CDisassemblerWindow::ToggleDock( size_t _sDock ) {
		if ( _sDock >= MX_D_TOTAL ) { return; }
		if ( m_pddDocks[_sDock] ) {
			CDisasmDock * pddDock = m_pddDocks[_sDock];
			if ( pddDock->Wnd() ) { ::DestroyWindow( pddDock->Wnd() ); }
			FocusListing();
		}
		else { ShowDock( _sDock ); }
		UpdateToolbar();
	}

	/**
	 * Puts every pane back where it starts (closing and recreating them).
	 **/
	void CDisassemblerWindow::ResetLayout() {
		for ( size_t I = MX_D_TOTAL; I--; ) {
			if ( m_pddDocks[I] && m_pddDocks[I]->Wnd() ) { ::DestroyWindow( m_pddDocks[I]->Wnd() ); }
		}
		for ( size_t I = 0; I < MX_D_DEFAULT; ++I ) { ShowDock( I ); }
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( pmsSplitter ) { pmsSplitter->ForceSizeUpdate(); }
		DocumentChanged();
		FocusListing();
	}

	/**
	 * Updates everything after the document changed.
	 **/
	void CDisassemblerWindow::DocumentChanged() {
		if ( m_pdlvListing ) {
			m_pdlvListing->SetOptions( m_bShowBytes, m_bArrows, m_bShowStack );
			m_pdlvListing->Refresh();
		}
		if ( m_pdcbContext ) { m_pdcbContext->Update( m_bLive, m_bFollowPc ); }
		if ( m_pdwpWorkspace ) {
			m_pdwpWorkspace->SetSourceInfo( m_swsSourceTitle, m_swsSourceDetails );
			m_pdwpWorkspace->Update( false );
		}
		if ( m_pdrpRegisters ) { m_pdrpRegisters->SetCpu( m_cCpu, m_ddDoc.Source() && m_ddDoc.Source()->Processors() ); }
		for ( size_t I = 0; I < MX_D_TABLES; ++I ) {
			if ( m_pdtpTables[I] ) { m_pdtpTables[I]->Rebuild( false ); }
		}
		if ( m_ui8HighlightKind == MX_DTK_REGISTER && !m_wsHighlight.empty() && m_ddDoc.Arch() ) { m_wsHighlightFamily = m_ddDoc.Arch()->RegisterFamily( m_wsHighlight ); }
		if ( m_bScanning && m_ddDoc.Revision() != m_ui64ScanRevision ) {
			StopScan( false );
			ViewStatus( _DEC_WS_AC6DF1C8_The_listing_changed__so_the_search_stopped_, true );
		}
		if ( m_pdobOverview ) { m_pdobOverview->Update(); }
		UpdateCaretPanes();
		UpdateToolbar();
	}

	/**
	 * Updates the panes that follow the caret.
	 **/
	void CDisassemblerWindow::UpdateCaretPanes() {
		const bool bCaret = m_pdlvListing && m_pdlvListing->HasCaret() && m_ddDoc.Source();
		const uint64_t ui64Caret = bCaret ? m_pdlvListing->CaretAddress() : 0;
		if ( m_pdipInspector ) { m_pdipInspector->Inspect( ui64Caret, bCaret ); }
		if ( m_pdxpXrefs ) { m_pdxpXrefs->ShowReferencesTo( ui64Caret, bCaret ); }
		if ( m_pdfpFlow ) { m_pdfpFlow->ShowCaret( ui64Caret, bCaret ); }
		if ( m_pdfpCalls ) { m_pdfpCalls->ShowCaret( ui64Caret, bCaret ); }
		if ( m_pdctTree ) { m_pdctTree->ShowCaret( ui64Caret, bCaret ); }
		if ( m_pdwpWorkspace && bCaret ) { m_pdwpWorkspace->SetCaret( ui64Caret ); }
		if ( m_pdobOverview ) { m_pdobOverview->Update(); }
		UpdateStatus();
	}

	/**
	 * Updates the status bar.
	 **/
	void CDisassemblerWindow::UpdateStatus() {
		CStatusBar * psbStatus = StatusBar();
		if ( !psbStatus ) { return; }
		try {
			const CDisasmSource * pdsSource = m_ddDoc.Source();
			CSecureWString swsParts[MX_SB_TOTAL];
			if ( !m_swsMessage.empty() ) { swsParts[MX_SB_MESSAGE] = m_swsMessage; }
			else if ( pdsSource ) {
				const CDisasmAnalysis & daAnalysis = m_ddDoc.Analysis();
				if ( m_ddDoc.IsCodeSpace() ) {
					swsParts[MX_SB_MESSAGE] = std::to_wstring( daAnalysis.Functions().size() );
					swsParts[MX_SB_MESSAGE] += CSecureWString( _DEC_WS_09725204__functions );
					swsParts[MX_SB_MESSAGE] += std::wstring( { L' ', wchar_t( 0x00B7 ), L' ' } );
					swsParts[MX_SB_MESSAGE] += std::to_wstring( daAnalysis.Stats().ui64Instructions );
					swsParts[MX_SB_MESSAGE] += CSecureWString( _DEC_WS_5EA24A33__instructions );
					swsParts[MX_SB_MESSAGE] += std::wstring( { L' ', wchar_t( 0x00B7 ), L' ' } );
					const uint64_t ui64Readable = std::max<uint64_t>( daAnalysis.Stats().ui64Readable, 1 );
					swsParts[MX_SB_MESSAGE] += std::to_wstring( (daAnalysis.Stats().ui64Code * 100 + ui64Readable / 2) / ui64Readable );
					swsParts[MX_SB_MESSAGE] += CSecureWString( _DEC_WS_2E49F5D6___of_the_readable_bytes_are_code );
				}
				else {
					swsParts[MX_SB_MESSAGE] = std::to_wstring( daAnalysis.Stats().ui64Readable );
					swsParts[MX_SB_MESSAGE] += CSecureWString( _DEC_WS_C1D51046__bytes );
				}
				if ( m_bLive ) {
					CSecureWString swsLive = _DEC_WS_F33D8391_Live;
					swsLive += std::wstring( { L' ', wchar_t( 0x00B7 ), L' ' } );
					swsParts[MX_SB_MESSAGE] = swsLive + swsParts[MX_SB_MESSAGE];
				}
			}
			else { swsParts[MX_SB_MESSAGE] = _DEC_WS_32EC6760_Open_an_executable__a_NES_ROM__or_any_other_file__or_disassemble_the_process_MHS_X_is_attached_to_; }
			if ( pdsSource && m_pdlvListing && m_pdlvListing->HasCaret() ) {
				const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
				swsParts[MX_SB_ADDRESS] = _DEC_WS_8AA850CA_Address_;
				swsParts[MX_SB_ADDRESS] += m_ddDoc.AddressText( ui64Caret, true );
				uint64_t ui64Offset = 0;
				if ( pdsSource->FileOffset( m_ddDoc.SpaceIndex(), ui64Caret, ui64Offset ) ) {
					swsParts[MX_SB_OFFSET] = _DEC_WS_5EF4AA07_File_offset_0x;
					std::wstring wsOff;
					CDisasmDocument::AppendHex( wsOff, ui64Offset, 6 );
					swsParts[MX_SB_OFFSET] += wsOff;
				}
				const uint32_t ui32Bank = pdsSource->BankAt( m_ddDoc.SpaceIndex(), ui64Caret );
				CSecureWString swsBankText;
				if ( pdsSource->BankText( m_ddDoc.SpaceIndex(), ui64Caret, swsBankText ) ) { swsParts[MX_SB_BANK] = swsBankText; }
				else if ( ui32Bank != CDisasmSource::MX_SV_NO_BANK ) {
					swsParts[MX_SB_BANK] = _DEC_WS_98A518DC_Bank_;
					std::wstring wsBank;
					CDisasmDocument::AppendHex( wsBank, ui32Bank, 2 );
					swsParts[MX_SB_BANK] += wsBank;
				}
				MX_DIS_INSTRUCTION diInstr;
				const size_t sLine = m_ddDoc.LineOf( ui64Caret );
				if ( sLine != SIZE_MAX && m_ddDoc.Lines()[sLine].ui8Kind == CDisasmDocument::MX_LK_CODE && m_ddDoc.Decode( ui64Caret, diInstr ) && diInstr.tTiming.ui16Cycles ) {
					swsParts[MX_SB_CYCLES] = _DEC_WS_1AA0AA83_Cycles_;
					swsParts[MX_SB_CYCLES] += std::to_wstring( diInstr.tTiming.ui16Cycles );
					if ( diInstr.tTiming.ui16CyclesMax > diInstr.tTiming.ui16Cycles ) {
						swsParts[MX_SB_CYCLES].push_back( wchar_t( 0x2013 ) );
						swsParts[MX_SB_CYCLES] += std::to_wstring( diInstr.tTiming.ui16CyclesMax );
					}
				}
			}
			for ( size_t I = 0; I < MX_SB_TOTAL; ++I ) { psbStatus->SetTextW( INT( I ), 0, swsParts[I].c_str() ); }
			psbStatus->SetItemTextColors( (m_bMessageWarning && !m_swsMessage.empty()) ? CPeControl::Colors().crBad : ::GetSysColor( COLOR_BTNTEXT ), ::GetSysColor( COLOR_GRAYTEXT ), MX_SB_MESSAGE );
		}
		catch ( ... ) {}
	}

	/**
	 * Sets the widths of the parts of the status bar.
	 **/
	void CDisassemblerWindow::UpdateStatusParts() {
		CStatusBar * psbStatus = StatusBar();
		if ( !psbStatus ) { return; }
		const LSW_RECT rClient = ClientRect( this );
		const INT iRight = INT( rClient.Width() ) - INT( psbStatus->ClientRect( this ).Height() );
		const INT iCycles = CPeControl::Scale( 100 );
		const INT iBank = CPeControl::Scale( (m_ddDoc.Source() && m_ddDoc.Source()->MappingRevision()) ? 170 : 80 );
		const INT iOffset = CPeControl::Scale( 150 );
		const INT iAddress = CPeControl::Scale( 130 );
		const CStatusBar::LSW_STATUS_PART spParts[] = {
			{ iRight - iCycles - iBank - iOffset - iAddress, TRUE },
			{ iRight - iCycles - iBank - iOffset, TRUE },
			{ iRight - iCycles - iBank, TRUE },
			{ iRight - iCycles, TRUE },
			{ iRight, TRUE },
		};
		psbStatus->SetParts( spParts, std::size( spParts ) );
		UpdateStatus();
	}

	/**
	 * Updates the toolbar.
	 **/
	void CDisassemblerWindow::UpdateToolbar() {
		CToolBar * ptbToolBar = static_cast<CToolBar *>(FindChild( CDisassemblerLayout::MX_W_TOOLBAR0 ));
		if ( !ptbToolBar || !ptbToolBar->Wnd() ) { return; }
		const bool bSource = m_ddDoc.Source() != nullptr;
		const bool bLiveSource = bSource && m_ddDoc.Source()->Live();
		auto fEnable = [&]( WORD _wId, bool _bEnable ) { ::SendMessageW( ptbToolBar->Wnd(), TB_ENABLEBUTTON, _wId, MAKELPARAM( _bEnable ? TRUE : FALSE, 0 ) ); };
		auto fCheck = [&]( WORD _wId, bool _bCheck ) { ::SendMessageW( ptbToolBar->Wnd(), TB_CHECKBUTTON, _wId, MAKELPARAM( _bCheck ? TRUE : FALSE, 0 ) ); };
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_BACK, !m_vBack.empty() );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_FORWARD, !m_vForward.empty() );
		fEnable( CDisassemblerLayout::MX_M_NAVIGATE_GOTO, bSource );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_AGAIN, bSource );
		fEnable( CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC, bLiveSource );
		fCheck( CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC, m_bLive );
		fEnable( CDisassemblerLayout::MX_M_EDIT_COPY, bSource && m_pdlvListing && m_pdlvListing->HasCaret() );
		fCheck( CDisassemblerLayout::MX_M_VIEW_WORKSPACE, m_pddDocks[MX_D_WORKSPACE] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_INSPECTOR, m_pddDocks[MX_D_INSPECTOR] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_REGISTERS, m_pddDocks[MX_D_REGISTERS] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_XREFS, m_pddDocks[MX_D_XREFS] != nullptr );
		fCheck( CDisassemblerLayout::MX_M_VIEW_FLOW, m_pddDocks[MX_D_FLOW] != nullptr );
	}

	/**
	 * Places the context band.
	 **/
	void CDisassemblerWindow::PlaceContextBar() {
		if ( !m_pdcbContext || !m_pdcbContext->Wnd() ) { return; }
		const LSW_RECT rClient = ClientRect( this );
		const CRebar * prRebar = static_cast<const CRebar *>(FindChild( CDisassemblerLayout::MX_W_REBAR0 ));
		const int iTop = prRebar ? int( prRebar->ClientRect( this ).Height() ) : 0;
		::SetWindowPos( m_pdcbContext->Wnd(), NULL, 0, iTop, int( rClient.Width() ), CDisasmContextBar::PreferredHeight(), SWP_NOZORDER | SWP_NOACTIVATE );
		if ( m_pdobOverview && m_pdobOverview->Wnd() ) {
			::SetWindowPos( m_pdobOverview->Wnd(), NULL, 0, iTop + CDisasmContextBar::PreferredHeight(), int( rClient.Width() ), CDisasmOverviewBar::PreferredHeight(),
				SWP_NOZORDER | SWP_NOACTIVATE | (m_bOverview ? SWP_SHOWWINDOW : SWP_HIDEWINDOW) );
		}
	}

	/**
	 * Describes the source in the Workspace pane and the title bar.
	 **/
	void CDisassemblerWindow::DescribeSource() {
		UpdateStatusParts();
		try {
			m_swsSourceTitle.clear();
			m_swsSourceDetails.clear();
			CSecureWString swsWindow = _DEC_WS_881E0F73_The_Codefather;
			const CDisasmSource * pdsSource = m_ddDoc.Source();
			const std::wstring wsDot( { L' ', wchar_t( 0x00B7 ), L' ' } );
			if ( pdsSource ) {
				m_swsSourceTitle = pdsSource->Name();
				const CDisasmNesSource * pdnsNes = dynamic_cast<const CDisasmNesSource *>(pdsSource);
				if ( pdnsNes ) {
					const CDisasmNesSource::MX_HEADER & hHeader = pdnsNes->Header();
					m_swsSourceDetails = hHeader.bNes20 ? CSecureWString( _DEC_WS_037D58DE_NES_2_0 ) : CSecureWString( _DEC_WS_62027C51_iNES );
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += CSecureWString( _DEC_WS_818E651C_Mapper_ );
					m_swsSourceDetails += std::to_wstring( hHeader.ui32Mapper );
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += std::to_wstring( hHeader.ui64PrgSize / 1024 );
					m_swsSourceDetails += CSecureWString( _DEC_WS_7B2BA36C__KiB_PRG );
					m_swsSourceDetails += wsDot;
					if ( hHeader.ui64ChrSize ) {
						m_swsSourceDetails += std::to_wstring( hHeader.ui64ChrSize / 1024 );
						m_swsSourceDetails += CSecureWString( _DEC_WS_B8BBA075__KiB_CHR );
					}
					else { m_swsSourceDetails += CSecureWString( _DEC_WS_95386A64_CHR_RAM ); }
					if ( hHeader.bBattery ) {
						m_swsSourceDetails += wsDot;
						m_swsSourceDetails += CSecureWString( _DEC_WS_1F93CD32_Battery );
					}
				}
				else if ( const CDisasmPeSource * pdpsPe = dynamic_cast<const CDisasmPeSource *>(pdsSource) ) {
					const CDisasmPeImage::MX_HEADERS & hInfo = pdpsPe->Info();
					m_swsSourceDetails = hInfo.b64 ? CSecureWString( _DEC_WS_351A6621_PE32_ ) : CSecureWString( _DEC_WS_A0A4AB25_PE32 );
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += hInfo.Dll() ? CSecureWString( _DEC_WS_AB74F1BC_DLL ) : CSecureWString( _DEC_WS_99D3D9D1_Executable );
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += m_ddDoc.Arch() ? m_ddDoc.Arch()->Name() : CSecureWString();
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += std::to_wstring( pdpsPe->Sections().size() ? pdpsPe->Sections().size() - 1 : 0 );
					m_swsSourceDetails += CSecureWString( _DEC_WS_2A4C0AFC__sections );
				}
				else if ( const CDisasmElfSource * pdesElf = dynamic_cast<const CDisasmElfSource *>(pdsSource) ) {
					m_swsSourceDetails = pdesElf->Is64() ? CSecureWString( _DEC_WS_5B4C5313_ELF64 ) : CSecureWString( _DEC_WS_CF580263_ELF32 );
					m_swsSourceDetails += wsDot;
					switch ( pdesElf->FileType() ) {
						case 1 : { m_swsSourceDetails += CSecureWString( _DEC_WS_4D2C8AAE_Relocatable_object ); break; }
						case 3 : { m_swsSourceDetails += CSecureWString( _DEC_WS_620B42EF_Shared_object ); break; }
						case 0xFF80 : { m_swsSourceDetails += CSecureWString( _DEC_WS_1372B36D_IOP_module__IRX_ ); break; }
						default : { m_swsSourceDetails += CSecureWString( _DEC_WS_99D3D9D1_Executable ); }
					}
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += m_ddDoc.Arch() ? m_ddDoc.Arch()->Name() : CSecureWString();
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += std::to_wstring( pdesElf->Sections().size() );
					m_swsSourceDetails += CSecureWString( _DEC_WS_2A4C0AFC__sections );
					if ( pdesElf->VuSpaces() ) {
						m_swsSourceDetails += wsDot;
						m_swsSourceDetails += std::to_wstring( pdesElf->VuSpaces() );
						m_swsSourceDetails += CSecureWString( _DEC_WS_2F574830__VU_microcode_spaces );
					}
				}
				else if ( const CDisasm3dsSource * pd3sCtr = dynamic_cast<const CDisasm3dsSource *>(pdsSource) ) {
					m_swsSourceDetails = pd3sCtr->FormatName();
					if ( !pd3sCtr->Title().empty() ) {
						m_swsSourceDetails += wsDot;
						m_swsSourceDetails += pd3sCtr->Title();
					}
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += m_ddDoc.Arch() ? m_ddDoc.Arch()->Name() : CSecureWString();
					if ( pdsSource->Spaces() > 1 ) {
						m_swsSourceDetails += wsDot;
						m_swsSourceDetails += std::to_wstring( pdsSource->Spaces() );
						m_swsSourceDetails += CSecureWString( _DEC_WS_3E382339__spaces );
					}
				}
				else if ( const CDisasmPsxSource * pdpsPsx = dynamic_cast<const CDisasmPsxSource *>(pdsSource) ) {
					m_swsSourceDetails = _DEC_WS_33DFCF31_PS_X_EXE;
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += m_ddDoc.Arch() ? m_ddDoc.Arch()->Name() : CSecureWString();
					m_swsSourceDetails += wsDot;
					std::wstring wsCount = std::to_wstring( pdpsPsx->TextSize() );
					for ( size_t I = wsCount.size(); I > 3; I -= 3 ) { wsCount.insert( I - 3, 1, L',' ); }
					m_swsSourceDetails += wsCount;
					m_swsSourceDetails += CSecureWString( _DEC_WS_0A2B2AE2__bytes_at_ );
					m_swsSourceDetails += m_ddDoc.AddressText( pdpsPsx->TextAddress(), true );
				}
				else if ( const CDisasmRawSource * pdrsRaw = dynamic_cast<const CDisasmRawSource *>(pdsSource) ) {
					m_swsSourceDetails = _DEC_WS_0B794257_Raw_binary;
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += m_ddDoc.Arch() ? m_ddDoc.Arch()->Name() : CSecureWString();
					m_swsSourceDetails += wsDot;
					std::wstring wsCount = std::to_wstring( pdrsRaw->Options().ui64Length );
					for ( size_t I = wsCount.size(); I > 3; I -= 3 ) { wsCount.insert( I - 3, 1, L',' ); }
					m_swsSourceDetails += wsCount;
					m_swsSourceDetails += CSecureWString( _DEC_WS_0A2B2AE2__bytes_at_ );
					m_swsSourceDetails += m_ddDoc.AddressText( pdrsRaw->Options().ui64Base, true );
				}
				else if ( const CDisasmNativeSource * pdnsNative = dynamic_cast<const CDisasmNativeSource *>(pdsSource) ) {
					m_swsSourceDetails = _DEC_WS_09F0867A_Process_;
					m_swsSourceDetails += std::to_wstring( pdnsNative->ProcessId() );
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += pdnsNative->Is32Bit() ? CSecureWString( _DEC_WS_12913220_32_bit ) : CSecureWString( _DEC_WS_CD1C5633_64_bit );
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += std::to_wstring( pdsSource->Spaces() );
					m_swsSourceDetails += CSecureWString( _DEC_WS_2F8F2196__modules );
				}
				else {
					m_swsSourceDetails = _DEC_WS_DA120A69_Running_emulator;
					m_swsSourceDetails += wsDot;
					m_swsSourceDetails += std::to_wstring( pdsSource->Spaces() );
					m_swsSourceDetails += CSecureWString( _DEC_WS_6AFD40AE__memory_regions );
				}
				swsWindow += std::wstring( { L' ', wchar_t( 0x2014 ), L' ' } );
				swsWindow += m_swsSourceTitle;
			}
			::SetWindowTextW( Wnd(), swsWindow.c_str() );
			if ( m_pdwpWorkspace ) { m_pdwpWorkspace->SetSourceInfo( m_swsSourceTitle, m_swsSourceDetails ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Reads the registers of the CPU (live sources).
	 **/
	void CDisassemblerWindow::ReadCpu() {
		m_bHaveCpu = m_ddDoc.ReadCpu( m_cCpu );
		if ( m_pdrpRegisters ) { m_pdrpRegisters->SetCpu( m_cCpu, m_ddDoc.Source() && m_ddDoc.Source()->Processors() ); }
	}

	/**
	 * Gets the current place.
	 *
	 * \return Returns the current place.
	 **/
	CDisassemblerWindow::MX_PLACE CDisassemblerWindow::CurrentPlace() const {
		MX_PLACE pPlace;
		pPlace.sSpace = m_ddDoc.SpaceIndex();
		pPlace.ui32Bank = m_ddDoc.Source() ? m_ddDoc.Source()->Bank( pPlace.sSpace ) : 0;
		pPlace.ui64Address = m_pdlvListing ? m_pdlvListing->CaretAddress() : 0;
		pPlace.sDock = FocusedDock();
		return pPlace;
	}

	/**
	 * Goes to a place.
	 *
	 * \param _pPlace The place.
	 **/
	void CDisassemblerWindow::GoToPlace( const MX_PLACE &_pPlace ) {
		if ( !m_ddDoc.Source() ) { return; }
		bool bChanged = false;
		if ( _pPlace.sSpace != m_ddDoc.SpaceIndex() && m_ddDoc.SetSpace( _pPlace.sSpace ) ) { bChanged = true; }
		if ( m_ddDoc.Source()->Bank( m_ddDoc.SpaceIndex() ) != _pPlace.ui32Bank && m_ddDoc.SetBank( _pPlace.ui32Bank ) ) { bChanged = true; }
		if ( bChanged ) { DocumentChanged(); }
		if ( m_pdlvListing ) { m_pdlvListing->SetCaretAddress( _pPlace.ui64Address, true ); }
		m_swsMessage.clear();
		UpdateCaretPanes();
		UpdateToolbar();
		if ( _pPlace.sDock < MX_D_TOTAL && m_pddDocks[_pPlace.sDock] ) {
			ShowDock( _pPlace.sDock );
			CDisasmDock * pddDock = m_pddDocks[_pPlace.sDock];
			if ( pddDock && pddDock->Content() && pddDock->Content()->Wnd() ) {
				::SetFocus( pddDock->Content()->Wnd() );
				return;
			}
		}
		FocusListing();
	}

	/**
	 * Copies text to the clipboard.
	 *
	 * \param _swsText The text.
	 **/
	void CDisassemblerWindow::CopyText( const CSecureWString &_swsText ) {
		if ( _swsText.empty() ) { return; }
		CPeControl::CopyText( Wnd(), _swsText );
	}

	/**
	 * Goes to the next or previous function.
	 *
	 * \param _bNext True for the next function.
	 **/
	void CDisassemblerWindow::StepFunction( bool _bNext ) {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() ) { return; }
		const auto & vFuncs = m_ddDoc.Analysis().Functions();
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		if ( _bNext ) {
			for ( const auto & fFunc : vFuncs ) {
				if ( fFunc.ui64Start > ui64Caret ) {
					GoTo( fFunc.ui64Start, true );
					return;
				}
			}
		}
		else {
			for ( size_t I = vFuncs.size(); I--; ) {
				if ( vFuncs[I].ui64Start < ui64Caret ) {
					GoTo( vFuncs[I].ui64Start, true );
					return;
				}
			}
		}
	}

	/**
	 * Goes to the target of a vector.
	 *
	 * \param _ui8Kind The CDisasmAnalysis::MX_ENTRY_KINDS value.
	 **/
	void CDisassemblerWindow::GoToEntry( uint8_t _ui8Kind ) {
		for ( const auto & eEntry : m_ddDoc.Analysis().Entries() ) {
			if ( eEntry.ui8Kind == _ui8Kind ) {
				GoTo( eEntry.ui64Address, true );
				return;
			}
		}
	}

	/**
	 * Sets an override at the caret and analyzes again.
	 *
	 * \param _ui8Override The CDisasmAnalysis::MX_OVERRIDES value.
	 **/
	void CDisassemblerWindow::OverrideCaret( uint8_t _ui8Override ) {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() || !m_ddDoc.IsCodeSpace() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		if ( m_ddDoc.Analysis().HasModes() && (m_ddDoc.Analysis().ModeAt( ui64Caret ) & MX_DM_THUMB) ) {
			if ( _ui8Override == CDisasmAnalysis::MX_O_CODE ) { _ui8Override = CDisasmAnalysis::MX_O_CODE_ALT; }
			else if ( _ui8Override == CDisasmAnalysis::MX_O_FUNCTION ) { _ui8Override = CDisasmAnalysis::MX_O_FUNCTION_ALT; }
		}
		if ( _ui8Override == CDisasmAnalysis::MX_O_NONE ) {
			if ( m_ddDoc.Override( ui64Caret ) != CDisasmAnalysis::MX_O_NONE ) { m_ddDoc.SetOverride( ui64Caret, CDisasmAnalysis::MX_O_NONE ); }
			else { m_ddDoc.SetOverride( ui64Caret, CDisasmAnalysis::MX_O_DATA ); }
		}
		else { m_ddDoc.SetOverride( ui64Caret, _ui8Override ); }
		DocumentChanged();
		if ( m_pdlvListing ) { m_pdlvListing->SetCaretAddress( ui64Caret, false ); }
		UpdateCaretPanes();
	}

	/**
	 * Decodes the code at the caret in the other instruction set (ARM or Thumb) and analyzes again.
	 **/
	void CDisassemblerWindow::SwitchModeCaret() {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() || !m_ddDoc.IsCodeSpace() || !m_ddDoc.Analysis().HasModes() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		const bool bThumb = (m_ddDoc.Analysis().ModeAt( ui64Caret ) & MX_DM_THUMB) != 0;
		const uint8_t ui8Old = m_ddDoc.Override( ui64Caret );
		const bool bFunction = ui8Old == CDisasmAnalysis::MX_O_FUNCTION || ui8Old == CDisasmAnalysis::MX_O_FUNCTION_ALT ||
			(m_ddDoc.Analysis().Flags( ui64Caret ) & CDisasmAnalysis::MX_F_FUNCTION);
		uint8_t ui8New;
		if ( bFunction ) { ui8New = bThumb ? uint8_t( CDisasmAnalysis::MX_O_FUNCTION ) : uint8_t( CDisasmAnalysis::MX_O_FUNCTION_ALT ); }
		else { ui8New = bThumb ? uint8_t( CDisasmAnalysis::MX_O_CODE ) : uint8_t( CDisasmAnalysis::MX_O_CODE_ALT ); }
		m_ddDoc.SetOverride( ui64Caret, ui8New );
		DocumentChanged();
		if ( m_pdlvListing ) { m_pdlvListing->SetCaretAddress( ui64Caret, false ); }
		UpdateCaretPanes();
	}

	/**
	 * Updates everything after the user changed how the caret line is shown, keeping the caret where it was.
	 *
	 * \param _ui64Caret The address of the caret.
	 **/
	void CDisassemblerWindow::AfterEdit( uint64_t _ui64Caret ) {
		DocumentChanged();
		if ( m_pdlvListing ) { m_pdlvListing->SetCaretAddress( _ui64Caret, false ); }
		UpdateCaretPanes();
	}

	/**
	 * Defines data at the caret.
	 *
	 * \param _ui8Type The CDisasmDocument::MX_DATA_TYPES value.
	 **/
	void CDisassemblerWindow::DefineCaret( uint8_t _ui8Type ) {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() || !m_ddDoc.Source() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		if ( _ui8Type == CDisasmDocument::MX_DT_NONE ) {
			if ( !m_ddDoc.RemoveDataDef( ui64Caret ) ) { return; }
		}
		else {
			if ( m_ddDoc.Analysis().Flags( ui64Caret ) & (CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_CODE_START) ) {
				::MessageBeep( MB_ICONWARNING );
				return;
			}
			uint64_t ui64Start = ui64Caret;
			CDisasmDocument::MX_DATA_DEF ddDef;
			if ( !m_ddDoc.DataDefAt( ui64Caret, ui64Start, ddDef ) ) { ui64Start = ui64Caret; }
			if ( !m_ddDoc.SetDataDef( ui64Start, _ui8Type, 0 ) ) {
				::MessageBeep( MB_ICONWARNING );
				return;
			}
		}
		AfterEdit( ui64Caret );
	}

	/**
	 * Marks the caret line as data, or, if it already is data, cycles its size (byte, word, double word, quad word).
	 **/
	void CDisassemblerWindow::CycleData() {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() || !m_ddDoc.IsCodeSpace() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		if ( m_ddDoc.Analysis().Flags( ui64Caret ) & (CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_CODE_START) ) {
			OverrideCaret( CDisasmAnalysis::MX_O_DATA );
			return;
		}
		uint64_t ui64Start = ui64Caret;
		uint32_t ui32Count = 0;
		uint8_t ui8Type = m_ddDoc.DataTypeAt( ui64Caret, ui64Start, ui32Count );
		CDisasmDocument::MX_DATA_DEF ddDef;
		const bool bDefined = m_ddDoc.DataDefAt( ui64Caret, ui64Start, ddDef );
		if ( !bDefined ) {
			ui64Start = ui64Caret;
			switch ( ui8Type ) {
				case CDisasmDocument::MX_DT_WORD : { ui8Type = CDisasmDocument::MX_DT_DWORD; break; }
				case CDisasmDocument::MX_DT_DWORD : { ui8Type = CDisasmDocument::MX_DT_QWORD; break; }
				default : { ui8Type = CDisasmDocument::MX_DT_BYTE; }
			}
		}
		else {
			switch ( ddDef.ui8Type ) {
				case CDisasmDocument::MX_DT_BYTE : { ui8Type = CDisasmDocument::MX_DT_WORD; break; }
				case CDisasmDocument::MX_DT_WORD : { ui8Type = CDisasmDocument::MX_DT_DWORD; break; }
				case CDisasmDocument::MX_DT_DWORD : { ui8Type = m_ddDoc.Analysis().PointerBytes() >= 4 ? uint8_t( CDisasmDocument::MX_DT_QWORD ) : uint8_t( CDisasmDocument::MX_DT_BYTE ); break; }
				default : { ui8Type = CDisasmDocument::MX_DT_BYTE; }
			}
		}
		if ( !m_ddDoc.SetDataDef( ui64Start, ui8Type, 1 ) ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		AfterEdit( ui64Caret );
	}

	/**
	 * Asks for the number of elements of an array and makes the data at the caret an array.
	 **/
	void CDisassemblerWindow::ArrayCaret() {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() || !m_ddDoc.Source() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		if ( m_ddDoc.Analysis().Flags( ui64Caret ) & (CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_CODE_START) ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		try {
			uint64_t ui64Start = ui64Caret;
			uint32_t ui32Count = 0;
			uint8_t ui8Type = m_ddDoc.DataTypeAt( ui64Caret, ui64Start, ui32Count );
			if ( ui8Type == CDisasmDocument::MX_DT_NONE || ui8Type == CDisasmDocument::MX_DT_STRING || ui8Type == CDisasmDocument::MX_DT_STRING16 ) {
				ui8Type = CDisasmDocument::MX_DT_BYTE;
				ui64Start = ui64Caret;
			}
			const uint32_t ui32Elem = std::max<uint32_t>( CDisasmDocument::DataTypeSize( ui8Type, m_ddDoc.Analysis().PointerBytes() ), 1 );
			uint64_t ui64Room = 0;
			const auto & vLines = m_ddDoc.Lines();
			for ( size_t I = m_ddDoc.FirstLineOf( ui64Start ); I < vLines.size(); ++I ) {
				const CDisasmDocument::MX_LINE & lLine = vLines[I];
				if ( lLine.ui64Address > ui64Start && lLine.ui8Kind == CDisasmDocument::MX_LK_LABEL ) { break; }
				if ( lLine.ui8Kind != CDisasmDocument::MX_LK_DATA && lLine.ui8Kind != CDisasmDocument::MX_LK_DEFINED && lLine.ui8Kind != CDisasmDocument::MX_LK_FILL ) {
					if ( lLine.ui8Kind == CDisasmDocument::MX_LK_LABEL || lLine.ui8Kind == CDisasmDocument::MX_LK_SEPARATOR ) { continue; }
					break;
				}
				if ( lLine.ui64Address + lLine.ui64Size <= ui64Start ) { continue; }
				ui64Room = lLine.ui64Address + lLine.ui64Size - ui64Start;
				if ( ui64Room >= 0x100000 ) { break; }
			}
			const uint64_t ui64Suggest = std::max<uint64_t>( ui64Room / ui32Elem, std::max<uint32_t>( ui32Count, 1 ) );
			CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
			ndpParms.swsHeaderText = _DEC_WS_60CDC1B3_Array;
			ndpParms.swsLabelText = _DEC_WS_72F0B4FE_Number_of_elements_;
			ndpParms.swsDefaultText = std::to_wstring( ui64Suggest );
			if ( TRUE != CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) { return; }
			const auto rCast = ee::CExpEvalContainer::ConvertResult( ndpParms.rResult, ee::EE_NC_UNSIGNED );
			const uint64_t ui64Count = rCast.u.ui64Val;
			if ( !ui64Count || ui64Count > 0x1000000 ) {
				::MessageBeep( MB_ICONWARNING );
				return;
			}
			if ( !m_ddDoc.SetDataDef( ui64Start, ui8Type, uint32_t( ui64Count ) ) ) {
				::MessageBeep( MB_ICONWARNING );
				return;
			}
			AfterEdit( ui64Caret );
		}
		catch ( ... ) {}
	}

	/**
	 * Sets how the operand of the instruction at the caret is shown.
	 *
	 * \param _ui8Kind The CDisasmDocument::MX_OPERAND_KINDS value.
	 **/
	void CDisassemblerWindow::FormatCaretOperand( uint8_t _ui8Kind ) {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		uint8_t ui8Op = 0;
		uint64_t ui64Value = 0;
		uint32_t ui32Bits = 0;
		if ( !m_ddDoc.FormattableOperand( ui64Caret, ui8Op, ui64Value, ui32Bits ) ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		m_ddDoc.SetOperandFormat( ui64Caret, ui8Op, _ui8Kind );
		AfterEdit( ui64Caret );
	}

	/**
	 * Shows a menu of enumerations for the operand of the instruction at the caret.
	 **/
	void CDisassemblerWindow::ChooseEnum() {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() ) { return; }
		const uint64_t ui64Caret = m_pdlvListing->CaretAddress();
		uint8_t ui8Op = 0;
		uint64_t ui64Value = 0;
		uint32_t ui32Bits = 0;
		if ( !m_ddDoc.FormattableOperand( ui64Caret, ui8Op, ui64Value, ui32Bits ) ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return; }
		UINT uiCmd = 0;
		try {
			const auto & vEnums = m_ddDoc.Enums();
			const CDisasmDocument::MX_OPERAND_FORMAT ofNow = m_ddDoc.OperandFormatAt( ui64Caret, ui8Op );
			const UINT uiFirst = CDisassemblerLayout::MX_M_CONTEXT_BASE + 1;
			for ( size_t I = 0; I < vEnums.size() && I < 4000; ++I ) {
				std::wstring wsItem = vEnums[I].swsName;
				std::wstring wsShown;
				if ( CDisasmEnums::Format( vEnums[I], ui64Value, ui32Bits, wsShown ) ) {
					wsItem.push_back( L'\t' );
					wsItem += wsShown;
				}
				const bool bNow = ofNow.ui8Kind == CDisasmDocument::MX_OK_ENUM && ofNow.swsEnum == vEnums[I].swsName;
				::AppendMenuW( hMenu, MF_STRING | (bNow ? MF_CHECKED : MF_UNCHECKED), uiFirst + UINT( I ), wsItem.c_str() );
			}
			if ( !vEnums.empty() ) { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); }
			::AppendMenuW( hMenu, MF_STRING, CDisassemblerLayout::MX_M_CONTEXT_BASE, CSecureWString( _DEC_WS_9C6545A1__Define_Enumerations___ ).c_str() );
			POINT pPt = {};
			::GetCursorPos( &pPt );
			uiCmd = UINT( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, pPt.x, pPt.y, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			hMenu = NULL;
			if ( uiCmd == CDisassemblerLayout::MX_M_CONTEXT_BASE ) {
				EditEnums();
				return;
			}
			if ( uiCmd >= uiFirst && uiCmd - uiFirst < vEnums.size() ) {
				const CSecureWString swsEnum = vEnums[uiCmd-uiFirst].swsName;
				m_ddDoc.SetOperandFormat( ui64Caret, ui8Op, CDisasmDocument::MX_OK_ENUM, swsEnum );
				AfterEdit( ui64Caret );
			}
		}
		catch ( ... ) {
			if ( hMenu ) { ::DestroyMenu( hMenu ); }
		}
	}

	/**
	 * Shows the Enumerations dialog.
	 **/
	void CDisassemblerWindow::EditEnums() {
		try {
			std::vector<CDisasmEnums::MX_ENUM> vEnums = m_ddDoc.Enums();
			if ( !CDisasmEnumDialog::Show( this, vEnums ) ) { return; }
			m_ddDoc.SetEnums( std::move( vEnums ) );
			if ( m_pdlvListing && m_pdlvListing->HasCaret() ) { AfterEdit( m_pdlvListing->CaretAddress() ); }
			else { DocumentChanged(); }
		}
		catch ( ... ) {}
	}

	/**
	 * Turns Live Sync on or off.
	 *
	 * \param _bOn True to turn it on.
	 **/
	void CDisassemblerWindow::SetLive( bool _bOn ) {
		if ( _bOn && (!m_ddDoc.Source() || !m_ddDoc.Source()->Live()) ) { _bOn = false; }
		m_bLive = _bOn;
		if ( Wnd() ) {
			if ( m_bLive ) { ::SetTimer( Wnd(), MX_T_LIVE, 300, NULL ); }
			else { ::KillTimer( Wnd(), MX_T_LIVE ); }
		}
		if ( m_pdcbContext ) { m_pdcbContext->Update( m_bLive, m_bFollowPc ); }
		UpdateToolbar();
		UpdateStatus();
	}

	/**
	 * Handles TBN_DROPDOWN: shows the history under the Back and Forward buttons.
	 *
	 * \param _lptbToolBar The notification data.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisassemblerWindow::TbnDropDown( LPNMTOOLBARW _lptbToolBar ) {
		if ( !_lptbToolBar ) { return LSW_H_CONTINUE; }
		const bool bBack = _lptbToolBar->iItem == CDisassemblerLayout::MX_M_NAVIGATE_BACK;
		const bool bForward = _lptbToolBar->iItem == CDisassemblerLayout::MX_M_NAVIGATE_FORWARD;
		if ( !bBack && !bForward ) { return LSW_H_CONTINUE; }
		RECT rButton = _lptbToolBar->rcButton;
		::MapWindowPoints( _lptbToolBar->hdr.hwndFrom, NULL, reinterpret_cast<POINT *>(&rButton), 2 );
		ShowHistoryMenu( rButton.left, rButton.bottom, bBack, bForward );
		return LSW_H_HANDLED;
	}

	/**
	 * Shows an address of any space, selecting a bank first if needed, and adds the place being left to the navigation history.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui32Bank The bank to select, or CDisasmSource::MX_SV_NO_BANK to keep the selected bank.
	 * \param _ui64Address The address.
	 **/
	void CDisassemblerWindow::NavigateTo( size_t _sSpace, uint32_t _ui32Bank, uint64_t _ui64Address ) {
		if ( !m_pdlvListing || !m_ddDoc.Source() || _sSpace >= m_ddDoc.Source()->Spaces() ) { return; }
		try {
			if ( m_pdlvListing->HasCaret() ) { Remember( CurrentPlace() ); }
			bool bChanged = false;
			if ( _sSpace != m_ddDoc.SpaceIndex() ) {
				if ( !m_ddDoc.SetSpace( _sSpace ) ) { return; }
				ReadCpu();
				bChanged = true;
			}
			if ( _ui32Bank != CDisasmSource::MX_SV_NO_BANK && m_ddDoc.Source()->Bank( _sSpace ) != _ui32Bank && m_ddDoc.SetBank( _ui32Bank ) ) { bChanged = true; }
			if ( bChanged ) { DocumentChanged(); }
			if ( m_ddDoc.LineOf( _ui64Address ) == SIZE_MAX ) {
				CSecureWString swsMsg = m_ddDoc.AddressText( _ui64Address, true );
				swsMsg += CSecureWString( _DEC_WS_054B9A75__is_not_in_this_address_space_ );
				ViewStatus( swsMsg, true );
				return;
			}
			m_pdlvListing->SetCaretAddress( _ui64Address, true );
			m_swsMessage.clear();
			UpdateCaretPanes();
			UpdateToolbar();
			FocusListing();
		}
		catch ( ... ) {}
	}

	/**
	 * Highlights every use of a word (a register, a name, a number, or a mnemonic) in the views, or stops highlighting.
	 *
	 * \param _wsWord The word (empty to stop highlighting).
	 * \param _ui8Kind The MX_DIS_TOKEN_KIND of the word (registers match every register they are part of or that is part of them).
	 **/
	void CDisassemblerWindow::SetHighlight( const std::wstring &_wsWord, uint8_t _ui8Kind ) {
		try {
			m_wsHighlight = _wsWord;
			m_ui8HighlightKind = _wsWord.empty() ? uint8_t( MX_DTK_TEXT ) : _ui8Kind;
			m_wsHighlightFamily.clear();
			if ( m_ui8HighlightKind == MX_DTK_REGISTER && m_ddDoc.Arch() ) { m_wsHighlightFamily = m_ddDoc.Arch()->RegisterFamily( _wsWord ); }
		}
		catch ( ... ) {
			m_wsHighlight.clear();
			m_wsHighlightFamily.clear();
			m_ui8HighlightKind = MX_DTK_TEXT;
		}
		if ( m_pdlvListing && m_pdlvListing->Wnd() ) { ::InvalidateRect( m_pdlvListing->Wnd(), NULL, FALSE ); }
		if ( m_pdfpFlow && m_pdfpFlow->Wnd() ) { ::InvalidateRect( m_pdfpFlow->Wnd(), NULL, FALSE ); }
		if ( m_pdfpCalls && m_pdfpCalls->Wnd() ) { ::InvalidateRect( m_pdfpCalls->Wnd(), NULL, FALSE ); }
		if ( m_pdxpXrefs && m_pdxpXrefs->Wnd() ) { ::InvalidateRect( m_pdxpXrefs->Wnd(), NULL, FALSE ); }
	}

	/**
	 * Determines whether a word is a use of the highlighted word.
	 *
	 * \param _wsText The word.
	 * \param _ui8Kind The MX_DIS_TOKEN_KIND of the word.
	 * \return Returns true if the word should be highlighted.
	 **/
	bool CDisassemblerWindow::HighlightMatches( const std::wstring &_wsText, uint8_t _ui8Kind ) const {
		if ( m_wsHighlight.empty() || _wsText.empty() ) { return false; }
		if ( m_ui8HighlightKind == MX_DTK_REGISTER || _ui8Kind == MX_DTK_REGISTER ) {
			if ( m_ui8HighlightKind != _ui8Kind ) { return false; }
			if ( _wsText == m_wsHighlight ) { return true; }
			try {
				const CDisasmArch * pdaArch = m_ddDoc.Arch();
				return pdaArch && !m_wsHighlightFamily.empty() && pdaArch->RegisterFamily( _wsText ) == m_wsHighlightFamily;
			}
			catch ( ... ) { return false; }
		}
		return _wsText == m_wsHighlight;
	}

	/**
	 * Gets what the listing shows.
	 *
	 * \param _ui64First Receives the address of the first visible line.
	 * \param _ui64Last Receives the last address of the last visible line.
	 * \param _ui64Caret Receives the address of the caret.
	 * \return Returns true if the listing shows lines.
	 **/
	bool CDisassemblerWindow::ListingView( uint64_t &_ui64First, uint64_t &_ui64Last, uint64_t &_ui64Caret ) const {
		if ( !m_pdlvListing || !m_pdlvListing->HasCaret() || !m_pdlvListing->VisibleRange( _ui64First, _ui64Last ) ) { return false; }
		_ui64Caret = m_pdlvListing->CaretAddress();
		return true;
	}

	/**
	 * Informs the window that the listing scrolled.
	 **/
	void CDisassemblerWindow::ListingScrolled() {
		if ( m_pdobOverview ) { m_pdobOverview->Update(); }
	}

	/**
	 * Forgets everything about the source that was being viewed (the history, the highlighted word, and searches).
	 **/
	void CDisassemblerWindow::ForgetSource() {
		m_vBack.clear();
		m_vForward.clear();
		StopScan( false );
		m_bLastHit = false;
		SetHighlight( std::wstring(), MX_DTK_TEXT );
		CDisasmTablePanel * pdtpResults = TablePanel( MX_D_RESULTS );
		if ( pdtpResults ) {
			try {
				pdtpResults->SetResults( CSecureWString( _DEC_WS_65DBC9F6_Search_Results ), std::vector<CDisasmSearch::MX_HIT>(), false );
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Asks whether to save changes to the file that have not been saved, before the file is closed.
	 *
	 * \return Returns false if the user cancelled (the file must stay open).
	 **/
	bool CDisassemblerWindow::ConfirmDiscardPatches() {
		if ( !m_ddDoc.Source() || !m_ddDoc.UnsavedPatches() ) { return true; }
		try {
			std::wstring wsAsk = CSecureWString( _DEC_WS_38BE4BA6_The_changes_to____ );
			wsAsk += m_ddDoc.Source()->Name();
			wsAsk += CSecureWString( _DEC_WS_1CC01A3B_____have_not_been_saved_to_a_file___Save_them_now_ );
			switch ( ::MessageBoxW( Wnd(), wsAsk.c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str(), MB_YESNOCANCEL | MB_ICONWARNING ) ) {
				case IDYES : { return SavePatchedFile(); }
				case IDNO : { return true; }
				default : { return false; }
			}
		}
		catch ( ... ) { return true; }
	}

	/**
	 * Asks where to save the file with its changes and saves it.
	 *
	 * \return Returns true if the file was saved.
	 **/
	bool CDisassemblerWindow::SavePatchedFile() {
		if ( !m_ddDoc.Source() || !m_ddDoc.Source()->FileImage() ) { return false; }
		try {
			std::vector<uint8_t> vFile;
			bool bChecksum = false;
			if ( !m_ddDoc.PatchedFile( vFile, bChecksum ) ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_A58364AA_The_file_could_not_be_put_together_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			OPENFILENAMEW ofnSave = { sizeof( ofnSave ) };
			CSecureWString swsFileName;
			swsFileName.resize( 0xFFFF + 2 );
			std::wstring wsSuggest;
			if ( !m_wsFilePath.empty() ) {
				const std::filesystem::path pPath( m_wsFilePath );
				wsSuggest = pPath.stem().wstring();
				wsSuggest += CSecureWString( _DEC_WS_A9E33F7E___patched_ );
				wsSuggest += pPath.extension().wstring();
			}
			else { wsSuggest = m_ddDoc.Source()->Name(); }
			if ( wsSuggest.size() < 0xFFFF ) { std::copy( wsSuggest.begin(), wsSuggest.end(), swsFileName.begin() ); }
			CSecureWString swsFilter = _DEC_WS_4AE32F8F_All_Files____________;
			for ( auto & wcC : swsFilter ) {
				if ( wcC == L'|' ) { wcC = L'\0'; }
			}
			CSecureWString swsTitle = _DEC_WS_6A4D9908_Save_Patched_File;
			std::wstring wsDir;
			if ( !m_wsFilePath.empty() ) { wsDir = std::filesystem::path( m_wsFilePath ).parent_path().wstring(); }
			ofnSave.hwndOwner = Wnd();
			ofnSave.lpstrFilter = swsFilter.c_str();
			ofnSave.lpstrFile = &swsFileName[0];
			ofnSave.nMaxFile = DWORD( swsFileName.size() );
			ofnSave.lpstrTitle = swsTitle.c_str();
			ofnSave.lpstrInitialDir = wsDir.empty() ? nullptr : wsDir.c_str();
			ofnSave.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
			if ( !::GetSaveFileNameW( &ofnSave ) ) { return false; }
			const std::filesystem::path pOut( ofnSave.lpstrFile );
			std::ofstream ofFile( pOut, std::ios::binary | std::ios::trunc );
			if ( !ofFile || (!vFile.empty() && !ofFile.write( reinterpret_cast<const char *>(vFile.data()), std::streamsize( vFile.size() ) )) ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_CE7593DF_The_file_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			ofFile.close();
			if ( !ofFile ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_CE7593DF_The_file_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return false;
			}
			m_ddDoc.SetPatchesSaved( true );
			std::wstring wsDone = CSecureWString( _DEC_WS_C2CA8F99_Saved____ );
			wsDone += pOut.filename().wstring();
			wsDone += bChecksum ? CSecureWString( _DEC_WS_F55948E1______the_checksum_in_its_header_was_updated__ ) : CSecureWString( _DEC_WS_A43EB4B7_____ );
			ViewStatus( CSecureWString( wsDone ), false );
			return true;
		}
		catch ( ... ) {
			lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_CE7593DF_The_file_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
			return false;
		}
	}

	/**
	 * Asks where to save the changes as an IPS or x64dbg patch and saves them.
	 **/
	void CDisassemblerWindow::ExportPatches() {
		if ( !m_ddDoc.Source() || m_ddDoc.Patches().Patches().empty() ) { return; }
		try {
			std::vector<uint8_t> vIps;
			const bool bIps = m_ddDoc.ExportIps( vIps );
			CSecureWString swsText;
			const bool b1337 = m_ddDoc.Export1337( swsText ) != 0;
			if ( !bIps && !b1337 ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_F8B3AD89_These_changes_cannot_be_saved_as_a_patch__IPS_patches_hold_changes_to_files_of_up_to_16_MiB__and_x64dbg_patches_hold_changes_to_Windows_executables__ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			CSecureWString swsFilter;
			if ( bIps && b1337 ) { swsFilter = _DEC_WS_51B4749B_IPS_Patches____ips____ips_x64dbg_Patches____1337____1337__; }
			else if ( bIps ) { swsFilter = _DEC_WS_4FFE4204_IPS_Patches____ips____ips__; }
			else { swsFilter = _DEC_WS_2AA7A38D_x64dbg_Patches____1337____1337__; }
			for ( auto & wcC : swsFilter ) {
				if ( wcC == L'|' ) { wcC = L'\0'; }
			}
			OPENFILENAMEW ofnSave = { sizeof( ofnSave ) };
			CSecureWString swsFileName;
			swsFileName.resize( 0xFFFF + 2 );
			std::wstring wsSuggest = m_wsFilePath.empty() ? std::wstring( m_ddDoc.Source()->Name() ) : std::filesystem::path( m_wsFilePath ).stem().wstring();
			if ( wsSuggest.size() < 0xFFFF ) { std::copy( wsSuggest.begin(), wsSuggest.end(), swsFileName.begin() ); }
			CSecureWString swsTitle = _DEC_WS_E74B07C4_Export_Patches;
			CSecureWString swsExt = bIps ? CSecureWString( _DEC_WS_5E7470CD_ips ) : CSecureWString( _DEC_WS_0328DB2E_1337 );
			ofnSave.hwndOwner = Wnd();
			ofnSave.lpstrFilter = swsFilter.c_str();
			ofnSave.lpstrFile = &swsFileName[0];
			ofnSave.nMaxFile = DWORD( swsFileName.size() );
			ofnSave.lpstrTitle = swsTitle.c_str();
			ofnSave.lpstrDefExt = swsExt.c_str();
			ofnSave.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
			if ( !::GetSaveFileNameW( &ofnSave ) ) { return; }
			const std::filesystem::path pOut( ofnSave.lpstrFile );
			std::wstring wsExt = pOut.extension().wstring();
			for ( auto & wcC : wsExt ) { wcC = wchar_t( std::towlower( wcC ) ); }
			bool bAs1337 = b1337 && (!bIps || ofnSave.nFilterIndex == 2);
			if ( b1337 && wsExt == std::wstring( CSecureWString( _DEC_WS_9ABF624A__1337 ) ) ) { bAs1337 = true; }
			if ( bIps && wsExt == std::wstring( CSecureWString( _DEC_WS_C09CAECE__ips ) ) ) { bAs1337 = false; }
			std::string sOut;
			if ( bAs1337 ) { sOut = ee::CExpEval::ToUtf8( swsText ); }
			else { sOut.assign( vIps.begin(), vIps.end() ); }
			std::ofstream ofFile( pOut, std::ios::binary | std::ios::trunc );
			if ( !ofFile || (!sOut.empty() && !ofFile.write( sOut.data(), std::streamsize( sOut.size() ) )) ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_A355E7F7_The_patch_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			ofFile.close();
			if ( !ofFile ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_A355E7F7_The_patch_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			std::wstring wsDone = CSecureWString( _DEC_WS_9CA34376_Exported_the_changes_to____ );
			wsDone += pOut.filename().wstring();
			wsDone += CSecureWString( _DEC_WS_A43EB4B7_____ );
			ViewStatus( CSecureWString( wsDone ), false );
		}
		catch ( ... ) {
			lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_A355E7F7_The_patch_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
		}
	}

	/**
	 * Asks for a format and a file and exports the space being viewed (or the selected lines) as assembly source, a listing, a
	 *	map, a C header, or a script for IDA or Ghidra.
	 *
	 * \param _bSelection True to export only the selected lines.
	 **/
	void CDisassemblerWindow::ExportListing( bool _bSelection ) {
		if ( !m_ddDoc.Source() || !m_ddDoc.Arch() ) { return; }
		CDisasmExport::MX_OPTIONS oOptions;
		if ( _bSelection ) {
			uint64_t ui64First = 0, ui64End = 0;
			if ( !m_pdlvListing || !m_pdlvListing->SelectedSpan( ui64First, ui64End ) || ui64End <= ui64First ) { return; }
			oOptions.ui64First = ui64First;
			oOptions.ui64End = ui64End;
		}
		try {
			CSecureWString swsFilter = _DEC_WS_5C526B4A_Assembly_Source____asm____asm_Listing____lst____lst_Map_of_Names____map____map_C_Header____h____h_IDC_Script_for_IDA____idc____idc_Python_Script_for_IDA_and_Ghidra____py____py__;
			for ( auto & wcC : swsFilter ) {
				if ( wcC == L'|' ) { wcC = L'\0'; }
			}
			OPENFILENAMEW ofnSave = { sizeof( ofnSave ) };
			CSecureWString swsFileName;
			swsFileName.resize( 0xFFFF + 2 );
			std::wstring wsSuggest = m_wsFilePath.empty() ? std::wstring( m_ddDoc.Source()->Name() ) : std::filesystem::path( m_wsFilePath ).stem().wstring();
			if ( wsSuggest.size() < 0xFFFF ) { std::copy( wsSuggest.begin(), wsSuggest.end(), swsFileName.begin() ); }
			CSecureWString swsTitle = _bSelection ? _DEC_WS_892F6DAC_Export_Selection : _DEC_WS_452013A2_Export;
			if ( m_ui8ExportFormat >= CDisasmExport::MX_EF_TOTAL ) { m_ui8ExportFormat = CDisasmExport::MX_EF_ASM; }
			CSecureWString swsExt = CDisasmExport::Extension( m_ui8ExportFormat );
			ofnSave.hwndOwner = Wnd();
			ofnSave.lpstrFilter = swsFilter.c_str();
			ofnSave.nFilterIndex = DWORD( m_ui8ExportFormat ) + 1;
			ofnSave.lpstrFile = &swsFileName[0];
			ofnSave.nMaxFile = DWORD( swsFileName.size() );
			ofnSave.lpstrTitle = swsTitle.c_str();
			ofnSave.lpstrDefExt = swsExt.c_str();
			ofnSave.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
			if ( !::GetSaveFileNameW( &ofnSave ) ) { return; }
			const std::filesystem::path pOut( ofnSave.lpstrFile );
			uint8_t ui8Format = (ofnSave.nFilterIndex >= 1 && ofnSave.nFilterIndex <= CDisasmExport::MX_EF_TOTAL) ? uint8_t( ofnSave.nFilterIndex - 1 ) : m_ui8ExportFormat;
			std::wstring wsExt = pOut.extension().wstring();
			for ( auto & wcC : wsExt ) { wcC = wchar_t( std::towlower( wcC ) ); }
			for ( uint8_t I = 0; I < CDisasmExport::MX_EF_TOTAL; ++I ) {
				std::wstring wsKnown( 1, L'.' );
				wsKnown += CDisasmExport::Extension( I );
				if ( wsExt == wsKnown ) { ui8Format = I; }
			}
			m_ui8ExportFormat = ui8Format;
			oOptions.ui8Format = ui8Format;
			std::ofstream ofFile( pOut, std::ios::binary | std::ios::trunc );
			bool bOk = !!ofFile;
			if ( bOk ) {
				const HCURSOR hOld = ::SetCursor( ::LoadCursorW( nullptr, IDC_WAIT ) );
				bOk = CDisasmExport::Write( m_ddDoc, oOptions, [&]( const std::string &_sText ) {
					return !!ofFile.write( _sText.data(), std::streamsize( _sText.size() ) );
				} );
				ofFile.close();
				bOk = bOk && !!ofFile;
				::SetCursor( hOld );
			}
			if ( !bOk ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_CE7593DF_The_file_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			std::wstring wsDone = CSecureWString( _DEC_WS_80103AE6_Exported_to____ );
			wsDone += pOut.filename().wstring();
			wsDone += CSecureWString( _DEC_WS_A43EB4B7_____ );
			ViewStatus( CSecureWString( wsDone ), false );
		}
		catch ( ... ) {
			lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_CE7593DF_The_file_could_not_be_written_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
		}
	}

	/**
	 * Asks for an IPS or x64dbg patch and applies it.
	 **/
	void CDisassemblerWindow::ImportPatches() {
		if ( !m_ddDoc.Source() || m_ddDoc.PatchTarget() == CDisasmSource::MX_PT_NONE ) { return; }
		try {
			OPENFILENAMEW ofnOpen = { sizeof( ofnOpen ) };
			CSecureWString swsFileName;
			swsFileName.resize( 0xFFFF + 2 );
			CSecureWString swsFilter = _DEC_WS_8146EBB4_All_Patches___ips___1337_IPS_Patches____ips____ips_x64dbg_Patches____1337____1337_All_Files____________;
			for ( auto & wcC : swsFilter ) {
				if ( wcC == L'|' ) { wcC = L'\0'; }
			}
			CSecureWString swsTitle = _DEC_WS_64968320_Import_Patches;
			ofnOpen.hwndOwner = Wnd();
			ofnOpen.lpstrFilter = swsFilter.c_str();
			ofnOpen.lpstrFile = &swsFileName[0];
			ofnOpen.nMaxFile = DWORD( swsFileName.size() );
			ofnOpen.lpstrTitle = swsTitle.c_str();
			ofnOpen.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
			if ( !::GetOpenFileNameW( &ofnOpen ) ) { return; }
			const std::filesystem::path pPath( ofnOpen.lpstrFile );
			std::error_code ecError;
			const uintmax_t uiSize = std::filesystem::file_size( pPath, ecError );
			if ( ecError || uiSize > 64ULL * 1024ULL * 1024ULL ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_ADA150E9_The_patch_could_not_be_read__or_it_is_larger_than_64_MiB_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			std::vector<uint8_t> vPatch( static_cast<size_t>(uiSize) );
			std::ifstream ifFile( pPath, std::ios::binary );
			if ( !ifFile || (uiSize && !ifFile.read( reinterpret_cast<char *>(vPatch.data()), std::streamsize( uiSize ) )) ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_0EA8745D_The_patch_could_not_be_read_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			size_t sApplied = 0, sSkipped = 0;
			bool bRead = false;
			const bool bIps = vPatch.size() >= 5 && vPatch[0] == 'P' && vPatch[1] == 'A' && vPatch[2] == 'T' && vPatch[3] == 'C' && vPatch[4] == 'H';
			if ( bIps ) { bRead = m_ddDoc.ImportIps( vPatch, sApplied, sSkipped ); }
			else {
				size_t sStart = 0;
				if ( vPatch.size() >= 3 && vPatch[0] == 0xEF && vPatch[1] == 0xBB && vPatch[2] == 0xBF ) { sStart = 3; }
				CSecureWString swsText = ee::CExpEval::ToUtf16<std::wstring>( std::string( vPatch.begin() + sStart, vPatch.end() ) );
				bRead = m_ddDoc.Import1337( swsText, sApplied, sSkipped );
			}
			if ( sApplied ) { DocumentChanged(); }
			if ( !bRead ) {
				lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_04AC0E6C_This_is_not_an_IPS_or_x64dbg_patch__or_it_does_not_fit_the_file_being_viewed_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
				return;
			}
			std::wstring wsDone = CSecureWString( _DEC_WS_09506595_Applied_ );
			wsDone += std::to_wstring( sApplied );
			wsDone += sApplied == 1 ? CSecureWString( _DEC_WS_A344B961__change ) : CSecureWString( _DEC_WS_2118DA7C__changes );
			if ( sSkipped ) {
				wsDone += CSecureWString( _DEC_WS_93F38417___skipped_ );
				wsDone += std::to_wstring( sSkipped );
				wsDone += bIps ? CSecureWString( _DEC_WS_608944C6__that_fell_outside_the_file ) : CSecureWString( _DEC_WS_8479B26F__whose_original_bytes_did_not_match );
			}
			wsDone += L'.';
			if ( sApplied && m_ddDoc.AnalysisStale() ) { wsDone += CSecureWString( _DEC_WS_021110A8___References_can_be_out_of_date_until_the_code_is_analyzed_again__F5__ ); }
			ViewStatus( CSecureWString( wsDone ), sSkipped != 0 );
		}
		catch ( ... ) {
			lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_0EA8745D_The_patch_could_not_be_read_ ).c_str(), CSecureWString( _DEC_WS_881E0F73_The_Codefather ).c_str() );
		}
	}

	/**
	 * Shows the Assemble dialog at the caret.
	 *
	 * \param _bBytes True to type bytes rather than an instruction.
	 **/
	void CDisassemblerWindow::AssembleAtCaret( bool _bBytes ) {
		if ( !m_ddDoc.Source() || !m_pdlvListing || !m_pdlvListing->HasCaret() ) { return; }
		if ( m_ddDoc.PatchTarget() == CDisasmSource::MX_PT_NONE ) {
			ViewStatus( _DEC_WS_887B478F_These_bytes_cannot_be_changed__the_memory_cannot_be_written__, true );
			return;
		}
		if ( !_bBytes && !m_ddDoc.CanAssemble() ) { _bBytes = true; }
		try {
			CDisasmAssembleDialog::MX_DATA dData;
			dData.pdvhHost = this;
			dData.pvHistory = &m_vAsmHistory;
			dData.ui64Address = m_pdlvListing->CaretAddress();
			dData.bBytes = _bBytes;
			dData.bFill = m_bAsmFill;
			dData.bKeep = m_bAsmKeep;
			CDisasmAssembleDialog::Show( this, dData );
			m_bAsmFill = dData.bFill;
			m_bAsmKeep = dData.bKeep;
			if ( dData.ui32Changes && m_pdlvListing ) {
				m_pdlvListing->SetCaretAddress( dData.ui64Address, false );
				FocusListing();
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Replaces the selected lines with NOPs.
	 **/
	void CDisassemblerWindow::FillWithNops() {
		if ( !m_ddDoc.Source() || !m_pdlvListing ) { return; }
		uint64_t ui64First = 0, ui64End = 0;
		if ( !m_pdlvListing->SelectedSpan( ui64First, ui64End ) || ui64End <= ui64First ) { return; }
		if ( ui64End - ui64First > 0x10000 ) {
			ViewStatus( _DEC_WS_19794E22_Select_at_most_64_KiB_to_fill_with_NOPs_, true );
			return;
		}
		try {
			std::vector<uint8_t> vBytes;
			if ( !m_ddDoc.Filler( ui64First, size_t( ui64End - ui64First ), vBytes ) || vBytes.empty() ) {
				ViewStatus( _DEC_WS_B7F2036A_There_is_no_NOP_for_this_instruction_set_, true );
				return;
			}
			const uint32_t ui32Ret = ApplyPatch( ui64First, vBytes, CSecureWString( _DEC_WS_52FE473D_NOPs ) );
			if ( ui32Ret == CDisasmDocument::MX_PR_NOT_PATCHABLE ) { ViewStatus( _DEC_WS_F14C5BB4_These_bytes_cannot_be_changed_, true ); }
			else if ( ui32Ret == CDisasmDocument::MX_PR_TOO_MANY ) { ViewStatus( _DEC_WS_69E509F0_The_list_of_changes_is_full_, true ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Puts back the original bytes of the changes in the selected lines.
	 **/
	void CDisassemblerWindow::RevertSelection() {
		if ( !m_ddDoc.Source() || !m_pdlvListing ) { return; }
		uint64_t ui64First = 0, ui64End = 0;
		if ( !m_pdlvListing->SelectedSpan( ui64First, ui64End ) || ui64End <= ui64First ) { return; }
		try {
			std::vector<uint32_t> vIds;
			for ( const auto & pPatch : m_ddDoc.Patches().Patches() ) {
				uint64_t ui64Addr = 0;
				if ( !m_ddDoc.PatchAddress( pPatch, ui64Addr ) ) { continue; }
				const uint64_t ui64PatchEnd = ui64Addr + pPatch.vPatched.size();
				if ( ui64Addr < ui64End && ui64PatchEnd > ui64First ) { vIds.push_back( pPatch.ui32Id ); }
			}
			if ( vIds.empty() ) {
				ViewStatus( _DEC_WS_6421BD4C_Nothing_was_changed_here_, false );
				return;
			}
			RevertPatches( vIds );
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the pane that has the keyboard focus.
	 *
	 * \return Returns the MX_DOCKS value, or SIZE_MAX if no pane has the focus.
	 **/
	size_t CDisassemblerWindow::FocusedDock() const {
		const HWND hFocus = ::GetFocus();
		if ( !hFocus ) { return SIZE_MAX; }
		for ( size_t I = 0; I < MX_D_TOTAL; ++I ) {
			const CDisasmDock * pddDock = m_pddDocks[I];
			if ( pddDock && pddDock->Wnd() && (pddDock->Wnd() == hFocus || ::IsChild( pddDock->Wnd(), hFocus )) ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Adds a place to the history of places to go back to.
	 *
	 * \param _pPlace The place.
	 **/
	void CDisassemblerWindow::Remember( const MX_PLACE &_pPlace ) {
		try {
			if ( m_vBack.size() >= 512 ) { m_vBack.erase( m_vBack.begin() ); }
			m_vBack.push_back( _pPlace );
			m_vForward.clear();
		}
		catch ( ... ) {}
	}

	/**
	 * Describes a place of the navigation history.
	 *
	 * \param _pPlace The place.
	 * \return Returns the description.
	 **/
	std::wstring CDisassemblerWindow::PlaceText( const MX_PLACE &_pPlace ) const {
		std::wstring wsRet;
		try {
			const CDisasmSource * pdsSource = m_ddDoc.Source();
			if ( !pdsSource ) { return wsRet; }
			const std::wstring wsDot( { L' ', wchar_t( 0x00B7 ), L' ' } );
			const bool bHere = _pPlace.sSpace == m_ddDoc.SpaceIndex() && pdsSource->Bank( _pPlace.sSpace ) == _pPlace.ui32Bank;
			if ( bHere ) {
				const uint32_t ui32Func = m_ddDoc.Analysis().FunctionAt( _pPlace.ui64Address );
				CSecureWString swsName;
				int64_t i64Off = 0;
				if ( m_ddDoc.AddressToSymbol( _pPlace.ui64Address, swsName, i64Off ) && !i64Off ) { wsRet = swsName; }
				else if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ) {
					wsRet = m_ddDoc.FunctionName( ui32Func );
					wsRet.push_back( L'+' );
					CDisasmDocument::AppendHex( wsRet, _pPlace.ui64Address - m_ddDoc.Analysis().Functions()[ui32Func].ui64Start, 1 );
				}
				if ( !wsRet.empty() ) { wsRet += wsDot; }
				wsRet += m_ddDoc.AddressText( _pPlace.ui64Address, true );
			}
			else {
				CDisasmSource::MX_SPACE sSpace;
				if ( pdsSource->Space( _pPlace.sSpace, sSpace ) ) {
					wsRet = sSpace.swsName;
					wsRet.push_back( L' ' );
				}
				wsRet += CDisasmTablePanel::HexText( _pPlace.ui64Address, pdsSource->Space( _pPlace.sSpace, sSpace ) ? sSpace.Last() : _pPlace.ui64Address );
				if ( pdsSource->Banks( _pPlace.sSpace ) > 1 ) {
					wsRet += wsDot;
					wsRet += CSecureWString( _DEC_WS_98A518DC_Bank_ );
					CDisasmDocument::AppendHex( wsRet, _pPlace.ui32Bank, 2 );
				}
			}
			if ( _pPlace.sDock < MX_D_TOTAL ) {
				const CSecureWString swsViews[MX_D_TOTAL] = {
					CSecureWString( _DEC_WS_0F6582BA_Workspace ), CSecureWString( _DEC_WS_1D24A4E1_Instruction_Inspector ), CSecureWString( _DEC_WS_837A6095_Registers ),
					CSecureWString( _DEC_WS_7E21D31C_Cross_References ), CSecureWString( _DEC_WS_63AF8B1D_Control_Flow ), CSecureWString( _DEC_WS_33F26644_Names ),
					CSecureWString( _DEC_WS_B728D480_Imports ), CSecureWString( _DEC_WS_23932DDC_Exports ), CSecureWString( _DEC_WS_DFB8B97F_Segments ),
					CSecureWString( _DEC_WS_7B275369_Strings ), CSecureWString( _DEC_WS_65DBC9F6_Search_Results ), CSecureWString( _DEC_WS_1F470AA4_Call_Graph ),
					CSecureWString( _DEC_WS_8388E3FB_Callers_and_Callees ),
				};
				wsRet += wsDot;
				wsRet += swsViews[_pPlace.sDock];
			}
		}
		catch ( ... ) {}
		return wsRet;
	}

	/**
	 * Shows a menu of the navigation history and goes to the place chosen.
	 *
	 * \param _iX The horizontal position of the menu, in screen coordinates.
	 * \param _iY The vertical position of the menu, in screen coordinates.
	 * \param _bBack True to list places to go back to.
	 * \param _bForward True to list places to go forward to.
	 **/
	void CDisassemblerWindow::ShowHistoryMenu( int _iX, int _iY, bool _bBack, bool _bForward ) {
		if ( (!_bBack || m_vBack.empty()) && (!_bForward || m_vForward.empty()) ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return; }
		try {
			constexpr UINT uiBackBase = 1, uiForwardBase = 1001;
			constexpr size_t sMax = 30;
			if ( _bForward ) {
				const size_t sCount = std::min( m_vForward.size(), sMax );
				for ( size_t I = sCount; I--; ) {
					const std::wstring wsText = PlaceText( m_vForward[m_vForward.size()-1-I] );
					::AppendMenuW( hMenu, MF_STRING, uiForwardBase + UINT( I ), wsText.c_str() );
				}
			}
			const std::wstring wsHere = PlaceText( CurrentPlace() );
			::AppendMenuW( hMenu, MF_STRING | MF_CHECKED | MF_GRAYED, 0, wsHere.c_str() );
			if ( _bBack ) {
				const size_t sCount = std::min( m_vBack.size(), sMax );
				for ( size_t I = 0; I < sCount; ++I ) {
					const std::wstring wsText = PlaceText( m_vBack[m_vBack.size()-1-I] );
					::AppendMenuW( hMenu, MF_STRING, uiBackBase + UINT( I ), wsText.c_str() );
				}
			}
			const UINT uiCmd = UINT( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, _iX, _iY, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			hMenu = NULL;
			if ( uiCmd >= uiForwardBase && uiCmd < uiForwardBase + sMax ) { StepHistory( false, size_t( uiCmd - uiForwardBase ) + 1 ); }
			else if ( uiCmd >= uiBackBase && uiCmd < uiBackBase + sMax ) { StepHistory( true, size_t( uiCmd - uiBackBase ) + 1 ); }
		}
		catch ( ... ) {
			if ( hMenu ) { ::DestroyMenu( hMenu ); }
		}
	}

	/**
	 * Goes back or forward through the navigation history.
	 *
	 * \param _bBack True to go back, false to go forward.
	 * \param _sSteps The number of places to move.
	 **/
	void CDisassemblerWindow::StepHistory( bool _bBack, size_t _sSteps ) {
		std::vector<MX_PLACE> & vFrom = _bBack ? m_vBack : m_vForward;
		std::vector<MX_PLACE> & vTo = _bBack ? m_vForward : m_vBack;
		if ( vFrom.empty() || !_sSteps ) { return; }
		try {
			MX_PLACE pHere = CurrentPlace();
			for ( size_t I = 0; I < _sSteps && !vFrom.empty(); ++I ) {
				vTo.push_back( pHere );
				pHere = vFrom.back();
				vFrom.pop_back();
			}
			GoToPlace( pHere );
		}
		catch ( ... ) {}
		UpdateToolbar();
	}

	/**
	 * Shows Jump Anywhere and goes to the place chosen.
	 **/
	void CDisassemblerWindow::JumpAnywhere() {
		if ( !m_ddDoc.Source() ) { return; }
		try {
			CDisasmJumpDialog::MX_DATA dData;
			if ( !CDisasmJumpDialog::Show( this, this, dData ) ) { return; }
			if ( dData.bChosen ) {
				if ( dData.rChosen.bText ) {
					GoToText( dData.rChosen.vCells.empty() ? std::wstring() : dData.rChosen.vCells[0] );
					return;
				}
				NavigateTo( dData.rChosen.sSpace == SIZE_MAX ? m_ddDoc.SpaceIndex() : dData.rChosen.sSpace, dData.rChosen.ui32Bank, dData.rChosen.ui64Address );
				return;
			}
			GoToText( dData.wsTyped );
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the Find dialog and searches.
	 *
	 * \param _ui8Kind The CDisasmSearch::MX_SEARCH_KINDS value to start with, or CDisasmSearch::MX_SK_TOTAL for the last one used.
	 **/
	void CDisassemblerWindow::ShowSearch( uint8_t _ui8Kind ) {
		if ( !m_ddDoc.Source() ) { return; }
		try {
			CDisasmSearch::MX_QUERY qQuery = m_qQuery;
			if ( _ui8Kind < CDisasmSearch::MX_SK_TOTAL ) {
				if ( qQuery.ui8Kind != _ui8Kind && (_ui8Kind == CDisasmSearch::MX_SK_BYTES || qQuery.ui8Kind == CDisasmSearch::MX_SK_BYTES) ) { qQuery.wsText.clear(); }
				qQuery.ui8Kind = _ui8Kind;
			}
			if ( qQuery.wsText.empty() && !m_wsHighlight.empty() && qQuery.ui8Kind != CDisasmSearch::MX_SK_BYTES ) { qQuery.wsText = m_wsHighlight; }
			if ( !CDisasmSearchDialog::Show( this, qQuery, m_vSearchHistory, m_ddDoc.Source()->Spaces() > 1 ) ) {
				FocusListing();
				return;
			}
			m_qQuery = qQuery;
			m_bQuery = true;
			m_bLastHit = false;
			auto aOld = std::find( m_vSearchHistory.begin(), m_vSearchHistory.end(), m_qQuery.wsText );
			if ( aOld != m_vSearchHistory.end() ) { m_vSearchHistory.erase( aOld ); }
			m_vSearchHistory.insert( m_vSearchHistory.begin(), m_qQuery.wsText );
			if ( m_vSearchHistory.size() > 20 ) { m_vSearchHistory.resize( 20 ); }
			RunSearch( false );
		}
		catch ( ... ) {}
	}

	/**
	 * Searches with the last search.
	 *
	 * \param _bReverse True to search in the other direction.
	 **/
	void CDisassemblerWindow::RunSearch( bool _bReverse ) {
		if ( !m_ddDoc.Source() || !m_pdlvListing ) { return; }
		if ( !m_bQuery ) {
			ShowSearch( CDisasmSearch::MX_SK_TOTAL );
			return;
		}
		StopScan( false );
		try {
			const bool bBackward = m_qQuery.bBackward != _bReverse;
			const bool bFindAll = m_qQuery.bFindAll && !_bReverse;
			const size_t sCaretLine = m_pdlvListing->HasCaret() ? m_ddDoc.LineOf( m_pdlvListing->CaretAddress() ) : SIZE_MAX;
			if ( m_qQuery.ui8Kind == CDisasmSearch::MX_SK_LISTING ) {
				size_t sFrom = 0;
				if ( sCaretLine != SIZE_MAX ) {
					const size_t sLine = m_pdlvListing->CaretLine();
					if ( bBackward ) { sFrom = sLine ? sLine - 1 : SIZE_MAX; }
					else { sFrom = sLine + 1; }
				}
				CDisasmSearch::BeginListingScan( m_ddDoc, m_qQuery.wsText, m_qQuery.bCase, sFrom, bBackward, bFindAll, m_lsScan );
				m_bScanning = true;
				m_ui64ScanRevision = m_ddDoc.Revision();
				StepScan();
				if ( m_bScanning ) { ::SetTimer( Wnd(), MX_T_SEARCH, 10, NULL ); }
				return;
			}
			std::vector<CDisasmSearch::MX_PATTERN> vPatterns;
			std::wstring wsError;
			if ( !CDisasmSearch::Compile( m_qQuery, vPatterns, wsError ) ) {
				ViewStatus( wsError, true );
				return;
			}
			if ( bFindAll ) {
				std::vector<CDisasmSearch::MX_HIT> vHits;
				bool bAll = true;
				if ( m_qQuery.bAllSpaces ) {
					for ( size_t S = 0; S < m_ddDoc.Source()->Spaces() && bAll; ++S ) {
						if ( S == m_ddDoc.SpaceIndex() ) {
							std::vector<CDisasmSearch::MX_HIT> vHere;
							bAll = CDisasmSearch::FindAllInDocument( m_ddDoc, vPatterns, CDisasmSearch::MX_SL_MAX_HITS - vHits.size(), vHere );
							vHits.insert( vHits.end(), vHere.begin(), vHere.end() );
						}
						else { bAll = CDisasmSearch::FindAllInSpace( (*m_ddDoc.Source()), S, vPatterns, CDisasmSearch::MX_SL_MAX_HITS, vHits ); }
					}
				}
				else { bAll = CDisasmSearch::FindAllInDocument( m_ddDoc, vPatterns, CDisasmSearch::MX_SL_MAX_HITS, vHits ); }
				ShowResults( vHits, !bAll );
				return;
			}
			uint64_t ui64From = m_pdlvListing->HasCaret() ? m_pdlvListing->CaretAddress() : m_ddDoc.Analysis().Base();
			if ( m_bLastHit && m_ddDoc.LineOf( m_ui64LastHit ) == sCaretLine ) { ui64From = m_ui64LastHit; }
			if ( bBackward ) { ui64From = ui64From ? ui64From - 1 : 0; }
			else { ++ui64From; }
			CDisasmSearch::MX_HIT hHit;
			bool bWrapped = false;
			if ( !CDisasmSearch::FindInDocument( m_ddDoc, vPatterns, ui64From, bBackward, hHit, bWrapped ) ) {
				CSecureWString swsMsg = _DEC_WS_317A9AE5_Not_found__;
				swsMsg += m_qQuery.wsText;
				ViewStatus( swsMsg, true );
				return;
			}
			GoTo( hHit.ui64Address, true );
			m_ui64LastHit = hHit.ui64Address;
			m_bLastHit = true;
			CSecureWString swsMsg = _DEC_WS_3B4C0E0C_Found_at_;
			swsMsg += m_ddDoc.AddressText( hHit.ui64Address, true );
			if ( bWrapped ) { swsMsg += CSecureWString( _DEC_WS_9EC7DCAE___the_search_wrapped_around_ ); }
			ViewStatus( swsMsg, false );
		}
		catch ( ... ) {}
	}

	/**
	 * Reads more of the listing for the search being done a part at a time, and shows what was found once it is done.
	 **/
	void CDisassemblerWindow::StepScan() {
		if ( !m_bScanning ) {
			if ( Wnd() ) { ::KillTimer( Wnd(), MX_T_SEARCH ); }
			return;
		}
		try {
			if ( m_ddDoc.Revision() != m_ui64ScanRevision ) {
				StopScan( false );
				ViewStatus( _DEC_WS_AC6DF1C8_The_listing_changed__so_the_search_stopped_, true );
				return;
			}
			if ( !CDisasmSearch::StepListingScan( m_ddDoc, m_lsScan, 20000 ) ) {
				CSecureWString swsMsg = _DEC_WS_B6F018A3_Searching_the_listing;
				swsMsg.push_back( wchar_t( 0x2026 ) );
				swsMsg.push_back( L' ' );
				swsMsg += std::to_wstring( m_lsScan.sTotal ? (m_lsScan.sDone * 100) / m_lsScan.sTotal : 100 );
				swsMsg += CSecureWString( _DEC_WS_457787BC____Esc_stops_it_ );
				ViewStatus( swsMsg, false );
				return;
			}
			const bool bFindAll = m_lsScan.bFindAll;
			StopScan( false );
			if ( bFindAll ) {
				ShowResults( m_lsScan.vHits, m_lsScan.bTruncated );
				return;
			}
			if ( m_lsScan.vHits.empty() ) {
				CSecureWString swsMsg = _DEC_WS_317A9AE5_Not_found__;
				swsMsg += m_lsScan.wsText;
				ViewStatus( swsMsg, true );
				return;
			}
			const CDisasmSearch::MX_HIT hHit = m_lsScan.vHits[0];
			GoTo( hHit.ui64Address, true );
			if ( m_pdlvListing ) { m_pdlvListing->SetCaretLine( hHit.sLine ); }
			UpdateCaretPanes();
			CSecureWString swsMsg = _DEC_WS_3B4C0E0C_Found_at_;
			swsMsg += m_ddDoc.AddressText( hHit.ui64Address, true );
			if ( m_lsScan.bWrapped ) { swsMsg += CSecureWString( _DEC_WS_9EC7DCAE___the_search_wrapped_around_ ); }
			ViewStatus( swsMsg, false );
		}
		catch ( ... ) { StopScan( false ); }
	}

	/**
	 * Stops searching the listing.
	 *
	 * \param _bTell True to say that the search stopped.
	 **/
	void CDisassemblerWindow::StopScan( bool _bTell ) {
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_T_SEARCH ); }
		if ( !m_bScanning ) { return; }
		m_bScanning = false;
		if ( _bTell ) { ViewStatus( _DEC_WS_CE5EEB4C_The_search_was_stopped_, false ); }
	}

	/**
	 * Lists matches in the Search Results pane.
	 *
	 * \param _vHits The matches.
	 * \param _bTruncated True if there were more matches than are listed.
	 **/
	void CDisassemblerWindow::ShowResults( const std::vector<CDisasmSearch::MX_HIT> &_vHits, bool _bTruncated ) {
		try {
			ShowDock( MX_D_RESULTS );
			CDisasmTablePanel * pdtpResults = TablePanel( MX_D_RESULTS );
			CSecureWString swsHeading = _DEC_WS_29258625_Search_Results_for_;
			swsHeading.push_back( wchar_t( 0x201C ) );
			swsHeading += m_qQuery.wsText;
			swsHeading.push_back( wchar_t( 0x201D ) );
			if ( pdtpResults ) { pdtpResults->SetResults( swsHeading, _vHits, _bTruncated ); }
			CSecureWString swsMsg = std::to_wstring( _vHits.size() );
			swsMsg += _vHits.size() == 1 ? CSecureWString( _DEC_WS_0A17968D__match ) : CSecureWString( _DEC_WS_071E77FB__matches );
			if ( _bTruncated ) { swsMsg += CSecureWString( _DEC_WS_F9A55FDC___the_list_is_full_ ); }
			ViewStatus( swsMsg, _vHits.empty() );
		}
		catch ( ... ) {}
	}

	/**
	 * Appends a shortcut to the text of a menu item.
	 *
	 * \param _hMenu The menu.
	 * \param _uiId The ID of the item.
	 * \param _bMods FCONTROL, FSHIFT, FALT.
	 * \param _wKey The virtual key.
	 **/
	void CDisassemblerWindow::AddShortcutText( HMENU _hMenu, UINT _uiId, BYTE _bMods, WORD _wKey ) {
		try {
			wchar_t wszText[256] = {};
			const int iLen = ::GetMenuStringW( _hMenu, _uiId, wszText, int( std::size( wszText ) ), MF_BYCOMMAND );
			if ( iLen <= 0 ) { return; }
			std::wstring wsText( wszText, size_t( iLen ) );
			ACCEL aAccel = { BYTE( FVIRTKEY | _bMods ), _wKey, 0 };
			wsText.push_back( L'\t' );
			wsText += CHelpers::AccelToPrintable( aAccel, true );
			MENUITEMINFOW miiInfo = { sizeof( miiInfo ) };
			miiInfo.fMask = MIIM_STRING;
			miiInfo.dwTypeData = &wsText[0];
			::SetMenuItemInfoW( _hMenu, _uiId, FALSE, &miiInfo );
		}
		catch ( ... ) {}
	}

}	// namespace mx
