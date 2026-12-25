#include "MXPeOverviewPage.h"
#include "MXPeFormat.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <cmath>

namespace mx {

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeOverviewPage::SetPeObject( const CPeObject * _poPeObject ) {
		Clear();
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			const std::wstring & wsPath = m_ppoPeObject->GetPath();
			const wchar_t wcSlashes[] = { L'\\', L'/', L'\0' };
			const size_t sSlash = wsPath.find_last_of( wcSlashes );
			m_swsTitle = CSecureWString( sSlash == std::wstring::npos ? wsPath : wsPath.substr( sSlash + 1 ) );
			m_swsSubtitle = CSecureWString( wsPath );

			m_vBadges.push_back( { m_ppoPeObject->Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32, MX_S_NONE } );
			m_vBadges.push_back( { CPeFormat::MachineName( m_ppoPeObject->CoffHeader().Machine ), MX_S_NONE } );
			m_vBadges.push_back( { FileKind(), MX_S_NONE } );
			m_vBadges.push_back( { CPeFormat::SubsystemName( m_ppoPeObject->Subsystem() ), MX_S_NONE } );
			if ( m_ppoPeObject->IsDotNet() ) { m_vBadges.push_back( { _DEC_WS_FAA58976__NET, MX_S_NONE } ); }
			if ( m_ppoPeObject->Certificates().size() ) { m_vBadges.push_back( { _DEC_WS_1917DDF5_Signed, MX_S_GOOD } ); }
			size_t sErrors = 0, sWarnings = 0;
			for ( auto & aFinding : m_ppoPeObject->Findings() ) {
				if ( aFinding.fsSeverity == CPeObject::MX_FS_ERROR ) { ++sErrors; }
				else if ( aFinding.fsSeverity == CPeObject::MX_FS_WARNING ) { ++sWarnings; }
			}
			if ( sErrors ) { m_vBadges.push_back( { CPeFormat::Dec( sErrors ) + (sErrors == 1 ? _DEC_WS_2D91EFF9__error : _DEC_WS_DF42145C__errors), MX_S_BAD } ); }
			if ( sWarnings ) { m_vBadges.push_back( { CPeFormat::Dec( sWarnings ) + (sWarnings == 1 ? _DEC_WS_4176FE87__warning : _DEC_WS_6893AF76__warnings), MX_S_WARNING } ); }

			BuildSummary();
			BuildVersion();
			BuildHashes();
			BuildLayout();
			BuildAnalysis();
		}
		catch ( ... ) {
			Clear();
			return false;
		}
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Builds the whole page as text (for copying).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeOverviewPage::ToText() const {
		CSecureWString swsText = m_swsTitle;
		auto fNewLine = [&]() {
			swsText.push_back( L'\r' );
			swsText.push_back( L'\n' );
		};
		fNewLine();
		swsText += m_swsSubtitle;
		fNewLine();
		for ( size_t I = 0; I < m_vBadges.size(); ++I ) {
			if ( I ) {
				swsText.push_back( L',' );
				swsText.push_back( L' ' );
			}
			swsText += m_vBadges[I].swsText;
		}
		fNewLine();
		for ( size_t I = 0; I < m_vBlocks.size(); ++I ) {
			const MX_BLOCK & bBlock = m_vBlocks[I];
			switch ( bBlock.btType ) {
				case MX_BT_HEADING : {
					fNewLine();
					swsText += bBlock.swsText;
					fNewLine();
					break;
				}
				case MX_BT_TILES : {
					for ( auto aControl : bBlock.vControls ) {
						swsText += static_cast<const CPeInfoTile *>(aControl)->ToText();
						fNewLine();
					}
					break;
				}
				case MX_BT_EXPANDERS : {
					for ( auto aControl : bBlock.vControls ) {
						swsText += static_cast<const CPeExpander *>(aControl)->ToText();
						fNewLine();
					}
					break;
				}
				default : {}
			}
		}
		return swsText;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeOverviewPage::Layout() {
		const int iMargin = Scale( 24 );
		const int iGap = Scale( 10 );
		const int iWidth = ContentWidth();
		const int iMinTile = Scale( 200 );
		int iY = HeaderBottom();
		size_t sTotal = 0;
		for ( auto & aBlock : m_vBlocks ) { sTotal += aBlock.vControls.size(); }
		HDWP hDwp = ::BeginDeferWindowPos( int( std::max<size_t>( sTotal, 1 ) ) );
		auto fPlace = [&]( CPeControl * _pcControl, int _iX, int _iTop, int _iW, int _iH ) {
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pcControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { _pcControl->Place( _iX, iScreenY, _iW, _iH ); }
		};
		for ( size_t I = 0; I < m_vBlocks.size(); ++I ) {
			MX_BLOCK & bBlock = m_vBlocks[I];
			switch ( bBlock.btType ) {
				case MX_BT_HEADING : {
					if ( I ) { iY += Scale( 14 ); }
					bBlock.iY = iY;
					iY += FontHeight( MX_F_HEADING ) + Scale( 8 );
					break;
				}
				case MX_BT_TILES : {
					bBlock.iY = iY;
					const int iCols = std::clamp( (iWidth + iGap) / (iMinTile + iGap), 1, 4 );
					const int iTileW = std::max( (iWidth - iGap * (iCols - 1)) / iCols, 0 );
					size_t sIdx = 0;
					while ( sIdx < bBlock.vControls.size() ) {
						if ( bBlock.vWide[sIdx] ) {
							CPeInfoTile * ptTile = static_cast<CPeInfoTile *>(bBlock.vControls[sIdx]);
							const int iH = CPeInfoTile::PreferredHeight( ptTile->HasNote() );
							fPlace( ptTile, iMargin, iY, iWidth, iH );
							iY += iH + iGap;
							++sIdx;
							continue;
						}
						size_t sEnd = sIdx;
						bool bNote = false;
						while ( sEnd < bBlock.vControls.size() && !bBlock.vWide[sEnd] && int( sEnd - sIdx ) < iCols ) {
							bNote = bNote || static_cast<CPeInfoTile *>(bBlock.vControls[sEnd])->HasNote();
							++sEnd;
						}
						const int iH = CPeInfoTile::PreferredHeight( bNote );
						for ( size_t J = sIdx; J < sEnd; ++J ) {
							fPlace( bBlock.vControls[J], iMargin + int( J - sIdx ) * (iTileW + iGap), iY, iTileW, iH );
						}
						iY += iH + iGap;
						sIdx = sEnd;
					}
					break;
				}
				case MX_BT_CONTROL : {
					bBlock.iY = iY;
					for ( auto aControl : bBlock.vControls ) {
						const int iH = CPeLayoutBar::PreferredHeight();
						fPlace( aControl, iMargin, iY, iWidth, iH );
						iY += iH + iGap;
					}
					break;
				}
				case MX_BT_EXPANDERS : {
					bBlock.iY = iY;
					for ( auto aControl : bBlock.vControls ) {
						const int iH = static_cast<CPeExpander *>(aControl)->PreferredHeight();
						fPlace( aControl, iMargin, iY, iWidth, iH );
						iY += iH + Scale( 8 );
					}
					break;
				}
			}
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		iY += iMargin;
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Removes all blocks and destroys their controls.
	 **/
	void CPeOverviewPage::Clear() {
		std::vector<CPeControl *> vControls;
		for ( auto & aBlock : m_vBlocks ) {
			for ( auto aControl : aBlock.vControls ) { vControls.push_back( aControl ); }
		}
		m_vBlocks.clear();
		for ( auto aControl : vControls ) { delete aControl; }
		m_vBadges.clear();
		m_swsTitle.clear();
		m_swsSubtitle.clear();
		m_iContentH = 0;
		m_iScrollY = 0;
	}

	/**
	 * Adds a heading block.
	 *
	 * \param _swsText The heading.
	 **/
	void CPeOverviewPage::AddHeading( const CSecureWString &_swsText ) {
		MX_BLOCK bBlock;
		bBlock.btType = MX_BT_HEADING;
		bBlock.swsText = _swsText;
		m_vBlocks.push_back( bBlock );
	}

	/**
	 * Adds a tile to the last block (a new tile block is started if the last block is not one).
	 *
	 * \param _swsLabel The label.
	 * \param _swsValue The value.
	 * \param _swsNote The note, or an empty string.
	 * \param _sStatus The status of the note.
	 * \param _bWide If true, the tile takes a whole row.
	 **/
	void CPeOverviewPage::AddTile( const CSecureWString &_swsLabel, const CSecureWString &_swsValue,
		const CSecureWString &_swsNote, MX_STATUS _sStatus, bool _bWide ) {
		if ( m_vBlocks.empty() || m_vBlocks.back().btType != MX_BT_TILES ) {
			MX_BLOCK bBlock;
			bBlock.btType = MX_BT_TILES;
			m_vBlocks.push_back( bBlock );
		}
		CPeInfoTile * ptTile = new( std::nothrow ) CPeInfoTile( ChildLayout( m_wNextId++ ), this );
		if ( !ptTile ) { throw std::bad_alloc(); }
		ptTile->SetText( _swsLabel, _swsValue, _swsNote, _sStatus );
		m_vBlocks.back().vControls.push_back( ptTile );
		m_vBlocks.back().vWide.push_back( _bWide );
	}

	/**
	 * Adds an expander to the last block (a new expander block is started if the last block is not one).
	 *
	 * \param _swsTitle The title.
	 * \param _swsSummary The summary.
	 * \param _sStatus The status of the summary.
	 * \param _vLines The lines.
	 **/
	void CPeOverviewPage::AddExpander( const CSecureWString &_swsTitle, const CSecureWString &_swsSummary, MX_STATUS _sStatus,
		const std::vector<CPeExpander::MX_LINE> &_vLines ) {
		if ( m_vBlocks.empty() || m_vBlocks.back().btType != MX_BT_EXPANDERS ) {
			MX_BLOCK bBlock;
			bBlock.btType = MX_BT_EXPANDERS;
			m_vBlocks.push_back( bBlock );
		}
		CPeExpander * peExpander = new( std::nothrow ) CPeExpander( ChildLayout( m_wNextId++, WS_TABSTOP ), this );
		if ( !peExpander ) { throw std::bad_alloc(); }
		peExpander->SetContent( _swsTitle, _swsSummary, _sStatus, _vLines );
		peExpander->SetOnToggle( [this]() { Layout(); } );
		m_vBlocks.back().vControls.push_back( peExpander );
		m_vBlocks.back().vWide.push_back( true );
	}

	/**
	 * Adds the summary tiles.
	 **/
	void CPeOverviewPage::BuildSummary() {
		const CPeObject & poPe = (*m_ppoPeObject);
		AddHeading( _DEC_WS_01955FFF_Summary );

		{
			CSecureWString swsNote = poPe.Is64() ? _DEC_WS_CD1C5633_64_bit : _DEC_WS_12913220_32_bit;
			if ( !poPe.Is64() && (poPe.CoffHeader().Characteristics & MX_IMAGE_FILE_LARGE_ADDRESS_AWARE) ) { swsNote = CPeFormat::Join( swsNote, L',', _DEC_WS_193A75EF_large_address_aware ); }
			AddTile( _DEC_WS_DAB8E618_Machine, CPeFormat::MachineName( poPe.CoffHeader().Machine ), swsNote );
		}
		AddTile( _DEC_WS_D91677E9_Format, poPe.Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32, FileKind() );
		{
			uint16_t ui16Maj, ui16Min;
			poPe.SubsystemVersion( ui16Maj, ui16Min );
			AddTile( _DEC_WS_2DC01B0D_Subsystem, CPeFormat::SubsystemName( poPe.Subsystem() ), _DEC_WS_4DD54AB1_Subsystem_version_ + CPeFormat::Version2( ui16Maj, ui16Min ) );
		}
		{
			const bool bAslr = (poPe.DllCharacteristics() & MX_IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE) != 0;
			AddTile( _DEC_WS_06516031_Image_base, CPeFormat::Hex( poPe.ImageBase(), 8 ), bAslr ? _DEC_WS_B0280511_Relocatable__ASLR_ : _DEC_WS_9581823C_Fixed_base, bAslr ? MX_S_GOOD : MX_S_NEUTRAL );
		}
		{
			const uint32_t ui32Entry = poPe.WinHeader().AddressOfEntryPoint;
			CSecureWString swsNote;
			MX_STATUS sStatus = MX_S_NONE;
			if ( !ui32Entry ) { swsNote = _DEC_WS_C867915F_No_entry_point; }
			else {
				const uint32_t ui32Sect = poPe.SectionByRva( ui32Entry );
				if ( ui32Sect == CPeObject::MX_ERROR ) {
					swsNote = _DEC_WS_F441A9A0_Not_inside_a_section;
					sStatus = MX_S_WARNING;
				}
				else {
					swsNote = _DEC_WS_401A09BC_In_ + SectionNameW( ui32Sect );
					if ( !(poPe.Sections()[ui32Sect].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) ) {
						swsNote += _DEC_WS_18FEF497___not_executable_;
						sStatus = MX_S_WARNING;
					}
				}
			}
			AddTile( _DEC_WS_1FC37F32_Entry_point_RVA, CPeFormat::Hex( ui32Entry, 8 ), swsNote, sStatus );
		}
		{
			CSecureWString swsNames;
			for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
				if ( I == 6 ) {
					swsNames += _DEC_WS_8723F52F______;
					break;
				}
				swsNames = CPeFormat::Join( swsNames, L',', SectionNameW( I ) );
			}
			AddTile( _DEC_WS_D2E021CE_Sections, CPeFormat::Dec( poPe.Sections().size() ), swsNames );
		}
		{
			CSecureWString swsLinker = CSecureWString( std::to_wstring( poPe.WinHeader().MajorLinkerVersion ) );
			swsLinker.push_back( L'.' );
			CPeFormat::AppendPadded( swsLinker, poPe.WinHeader().MinorLinkerVersion, 2 );
			CSecureWString swsNote;
			MX_STATUS sStatus = MX_S_NONE;
			const CSecureWString swsTool = Toolchain( swsNote, sStatus );
			AddTile( _DEC_WS_B39A2B4B_Linker_version, swsLinker, swsTool );
			if ( !swsNote.empty() ) { AddTile( _DEC_WS_D28E0477_Packer, swsNote, _DEC_WS_1BEEA847_Detected_from_the_section_names, sStatus ); }
		}
		{
			const uint32_t ui32Time = poPe.CoffHeader().TimeDateStamp;
			if ( !ui32Time ) { AddTile( _DEC_WS_A515C2B0_Time_stamp, _DEC_WS_C5CF792A_Not_set ); }
			else if ( uint64_t( ui32Time ) > CPeFormat::NowUnix() + 86400ULL ) {
				AddTile( _DEC_WS_A515C2B0_Time_stamp, CPeFormat::Hex( ui32Time, 8 ), _DEC_WS_94D9B2EB_In_the_future__likely_a_reproducible_build_hash, MX_S_NEUTRAL );
			}
			else { AddTile( _DEC_WS_A515C2B0_Time_stamp, CPeFormat::DateText( ui32Time ), CPeFormat::Hex( ui32Time, 8 ) ); }
		}
		AddTile( _DEC_WS_426331F8_Size_of_image, CPeFormat::SizeText( poPe.SizeOfImage() ), _DEC_WS_7D78A9E1_Headers__ + CPeFormat::SizeText( poPe.SizeOfHeaders() ) );
		AddTile( _DEC_WS_874FB9B9_File_size, CPeFormat::SizeText( poPe.FileSize() ) );
		{
			const uint32_t ui32Stored = poPe.StoredChecksum();
			if ( !poPe.FileStatsComputed() ) { AddTile( _DEC_WS_2719BDCC_Checksum, CPeFormat::Hex( ui32Stored, 8 ), _DEC_WS_D6A7B85E_Could_not_be_checked, MX_S_NEUTRAL ); }
			else if ( !ui32Stored ) { AddTile( _DEC_WS_2719BDCC_Checksum, _DEC_WS_C5CF792A_Not_set, _DEC_WS_B807BFE0_Computed__ + CPeFormat::Hex( poPe.FileChecksum(), 8 ), MX_S_NEUTRAL ); }
			else if ( ui32Stored == poPe.FileChecksum() ) { AddTile( _DEC_WS_2719BDCC_Checksum, CPeFormat::Hex( ui32Stored, 8 ), _DEC_WS_4DC61AFB_Valid, MX_S_GOOD ); }
			else { AddTile( _DEC_WS_2719BDCC_Checksum, CPeFormat::Hex( ui32Stored, 8 ), _DEC_WS_455B0E11_Mismatch__computed_ + CPeFormat::Hex( poPe.FileChecksum(), 8 ), MX_S_WARNING ); }
		}
		{
			uint16_t ui16Maj, ui16Min;
			poPe.OsVersion( ui16Maj, ui16Min );
			const uint32_t ui32Ver = (uint32_t( ui16Maj ) << 16) | ui16Min;
			CSecureWString swsName;
			switch ( ui32Ver ) {
				case 0x00030000 : {}		MX_FALLTHROUGH
				case 0x0003000A : { swsName = _DEC_WS_493ECA4C_Windows_NT_3_x; break; }
				case 0x00040000 : { swsName = _DEC_WS_FDBB6EEC_Windows_NT_4_0___95; break; }
				case 0x00050000 : { swsName = _DEC_WS_3DABE606_Windows_2000; break; }
				case 0x00050001 : { swsName = _DEC_WS_188456AD_Windows_XP; break; }
				case 0x00050002 : { swsName = _DEC_WS_D1F06E23_Windows_XP_x64___Server_2003; break; }
				case 0x00060000 : { swsName = _DEC_WS_3D9798AD_Windows_Vista; break; }
				case 0x00060001 : { swsName = _DEC_WS_E176D668_Windows_7; break; }
				case 0x00060002 : { swsName = _DEC_WS_71C9CBF9_Windows_8; break; }
				case 0x00060003 : { swsName = _DEC_WS_D2C82BEC_Windows_8_1; break; }
				case 0x000A0000 : { swsName = _DEC_WS_D449D85A_Windows_10_or_later; break; }
				default : {}
			}
			AddTile( _DEC_WS_42141714_Minimum_OS_version, CPeFormat::Version2( ui16Maj, ui16Min ), swsName );
		}
		{
			const CPeObject::MX_DEBUG_INFO * pdiCodeView = nullptr;
			for ( auto & aInfo : poPe.DebugInfo() ) {
				if ( aInfo.bCodeView ) {
					pdiCodeView = &aInfo;
					break;
				}
			}
			if ( pdiCodeView ) {
				const std::string & sPath = pdiCodeView->sPdbPath;
				const char cSlashes[] = { '\\', '/', '\0' };
				const size_t sSlash = sPath.find_last_of( cSlashes );
				CSecureWString swsNote = (pdiCodeView->bRsds ? _DEC_WS_48CD0293_RSDS : _DEC_WS_C9159EA2_NB10);
				swsNote += _DEC_WS_ED8BB903___age_ + CPeFormat::Dec( pdiCodeView->ui32Age );
				AddTile( _DEC_WS_098264DC_Debug_information, CPeFormat::Wide( sSlash == std::string::npos ? sPath : sPath.substr( sSlash + 1 ) ), swsNote );
			}
			else if ( poPe.DebugInfo().size() ) {
				AddTile( _DEC_WS_098264DC_Debug_information, CPeFormat::Dec( poPe.DebugInfo().size() ) + _DEC_WS_0B5C296A__debug_entries, _DEC_WS_8AA9F01F_No_PDB_reference );
			}
			else { AddTile( _DEC_WS_098264DC_Debug_information, _DEC_WS_DFA2AFF1_None ); }
		}
		if ( poPe.FileStatsComputed() ) {
			const double dEntropy = poPe.FileEntropy();
			const bool bHigh = dEntropy >= 7.2;
			AddTile( _DEC_WS_31A8F9E1_Entropy, CPeFormat::Fixed( dEntropy, 2 ) + _DEC_WS_588E91B4__bits_per_byte, bHigh ? _DEC_WS_D21FC0FC_High__likely_compressed_or_encrypted : CSecureWString(), bHigh ? MX_S_WARNING : MX_S_NONE );
		}
		{
			if ( poPe.OverlaySize() ) {
				CSecureWString swsNote = _DEC_WS_FE24A2DF_At_ + CPeFormat::Hex( poPe.OverlayOffset(), 8 );
				for ( auto & aCert : poPe.Certificates() ) {
					if ( aCert.ui64FileOffset >= poPe.OverlayOffset() ) {
						swsNote += _DEC_WS_851ABBF5___holds_the_certificate_table;
						break;
					}
				}
				AddTile( _DEC_WS_76420522_Overlay, CPeFormat::SizeText( poPe.OverlaySize() ), swsNote );
			}
			else { AddTile( _DEC_WS_76420522_Overlay, _DEC_WS_DFA2AFF1_None ); }
		}
		if ( poPe.IsDotNet() ) {
			uint16_t ui16Maj, ui16Min;
			const uint32_t ui32Flags = poPe.ClrInfo( ui16Maj, ui16Min );
			CSecureWString swsNote;
			if ( ui32Flags & 0x1 ) { swsNote = CPeFormat::Join( swsNote, L',', _DEC_WS_3439E68B_IL_only ); }
			if ( ui32Flags & 0x2 ) { swsNote = CPeFormat::Join( swsNote, L',', _DEC_WS_A3F9E4D6_32_bit_required ); }
			if ( ui32Flags & 0x20000 ) { swsNote = CPeFormat::Join( swsNote, L',', _DEC_WS_7C177520_32_bit_preferred ); }
			if ( ui32Flags & 0x8 ) { swsNote = CPeFormat::Join( swsNote, L',', _DEC_WS_C605F9C6_strong_name_signed ); }
			AddTile( _DEC_WS_4DB3F18F_CLR_runtime, CPeFormat::Version2( ui16Maj, ui16Min ), swsNote );
		}
		if ( poPe.HasRichHeader() ) {
			uint16_t ui16MaxBuild = 0;
			for ( auto & aEntry : poPe.RichEntries() ) { ui16MaxBuild = std::max( ui16MaxBuild, aEntry.ui16Build ); }
			AddTile( _DEC_WS_104ACC22_Rich_header, CPeFormat::Dec( poPe.RichEntries().size() ) + _DEC_WS_8B33F6A2__tool_entries, _DEC_WS_244E29AB_Newest_tool_build__ + CPeFormat::Dec( ui16MaxBuild ) );
		}
	}

	/**
	 * Adds the version-information tiles.
	 **/
	void CPeOverviewPage::BuildVersion() {
		CPeObject::MX_VERSION_INFO viInfo;
		if ( !m_ppoPeObject->GetVersionInfo( viInfo ) ) { return; }
		AddHeading( _DEC_WS_1C56289C_Version_information );
		auto fFind = [&]( const CSecureWString &_swsKey ) -> CSecureWString {
			for ( auto & aString : viInfo.vStrings ) {
				if ( ::CompareStringOrdinal( aString.wsKey.c_str(), int( aString.wsKey.size() ), _swsKey.c_str(), int( _swsKey.size() ), TRUE ) == CSTR_EQUAL ) {
					return CSecureWString( aString.wsValue );
				}
			}
			return CSecureWString();
		};
		struct MX_FIELD {
			CSecureWString											swsKey;
			CSecureWString											swsLabel;
			bool													bWide;
		};
		const MX_FIELD fFields[] = {
			{ _DEC_WS_B91EDAA1_FileDescription, _DEC_WS_0EBEDBBC_File_description, false },
			{ _DEC_WS_3115C37D_CompanyName, _DEC_WS_800230D3_Company, false },
			{ _DEC_WS_D5C9130A_ProductName, _DEC_WS_B078F041_Product_name, false },
			{ _DEC_WS_B719A4B4_FileVersion, _DEC_WS_893B323C_File_version, false },
			{ _DEC_WS_268A34A0_ProductVersion, _DEC_WS_937075D1_Product_version, false },
			{ _DEC_WS_208ABFC4_OriginalFilename, _DEC_WS_9CCA7846_Original_file_name, false },
			{ _DEC_WS_4828FEFB_InternalName, _DEC_WS_7A5FD326_Internal_name, false },
			{ _DEC_WS_F319DD29_LegalCopyright, _DEC_WS_BA709750_Copyright, true },
			{ _DEC_WS_A6E8F47C_Comments, _DEC_WS_A6E8F47C_Comments, true },
		};
		size_t sAdded = 0;
		for ( auto & aField : fFields ) {
			const CSecureWString swsValue = fFind( aField.swsKey );
			if ( swsValue.empty() ) { continue; }
			AddTile( aField.swsLabel, swsValue, CSecureWString(), MX_S_NONE, aField.bWide );
			++sAdded;
		}
		if ( viInfo.bHasFixed ) {
			CSecureWString swsFlags;
			if ( viInfo.ui32FileFlags & 0x01 ) { swsFlags = CPeFormat::Join( swsFlags, L',', _DEC_WS_AD6468A3_Debug ); }
			if ( viInfo.ui32FileFlags & 0x02 ) { swsFlags = CPeFormat::Join( swsFlags, L',', _DEC_WS_96295662_Pre_release ); }
			if ( viInfo.ui32FileFlags & 0x04 ) { swsFlags = CPeFormat::Join( swsFlags, L',', _DEC_WS_4C4154EF_Patched ); }
			if ( viInfo.ui32FileFlags & 0x08 ) { swsFlags = CPeFormat::Join( swsFlags, L',', _DEC_WS_D8E35AC5_Private_build ); }
			if ( viInfo.ui32FileFlags & 0x20 ) { swsFlags = CPeFormat::Join( swsFlags, L',', _DEC_WS_5894A87B_Special_build ); }
			AddTile( _DEC_WS_D0A56329_Fixed_file_version, CPeFormat::Version4( viInfo.ui32FileVersionMs, viInfo.ui32FileVersionLs ),
				_DEC_WS_B8AE3842_Product_ + CPeFormat::Version4( viInfo.ui32ProductVersionMs, viInfo.ui32ProductVersionLs ) + (swsFlags.empty() ? CSecureWString() : CSecureWString( _DEC_WS_4605DD0F___ + swsFlags )) );
			++sAdded;
		}
		if ( !sAdded ) { m_vBlocks.pop_back(); }
	}

	/**
	 * Adds the hash tiles.
	 **/
	void CPeOverviewPage::BuildHashes() {
		const CPeObject & poPe = (*m_ppoPeObject);
		if ( !poPe.FileStatsComputed() ) { return; }
		AddHeading( _DEC_WS_18535DD1_Hashes );
		AddTile( _DEC_WS_11F5C49E_SHA_256, CPeFormat::HexBytes( poPe.Sha256(), 32 ), CSecureWString(), MX_S_NONE, true );
		AddTile( _DEC_WS_E79D8FF6_SHA_1, CPeFormat::HexBytes( poPe.Sha1(), 20 ), CSecureWString(), MX_S_NONE, true );
		AddTile( _DEC_WS_45A589A3_MD5, CPeFormat::HexBytes( poPe.Md5(), 16 ) );
		AddTile( _DEC_WS_FF55531A_CRC_32, CPeFormat::Hex( poPe.Crc32(), 8 ) );
	}

	/**
	 * Adds the file-layout bar.
	 **/
	void CPeOverviewPage::BuildLayout() {
		const CPeObject & poPe = (*m_ppoPeObject);
		const uint64_t ui64Total = poPe.FileSize();
		if ( !ui64Total ) { return; }
		AddHeading( _DEC_WS_1E916248_File_layout );

		static const COLORREF s_crPalette[] = {
			RGB( 0x9B, 0x87, 0xD2 ), RGB( 0x2A, 0x9D, 0x8F ), RGB( 0xDB, 0x70, 0x93 ), RGB( 0x66, 0xAA, 0x5A ),
			RGB( 0x5C, 0x6B, 0xC0 ), RGB( 0x78, 0x90, 0x9C ),
		};
		struct MX_PART {
			uint64_t												ui64Start;
			uint64_t												ui64Size;
			COLORREF												crColor;
			CSecureWString											swsLabel;
			double													dEntropy;
			bool													bEntropy;
		};
		std::vector<MX_PART> vParts;
		const uint64_t ui64Headers = std::min<uint64_t>( poPe.SizeOfHeaders(), ui64Total );
		if ( ui64Headers ) { vParts.push_back( { 0, ui64Headers, RGB( 0x96, 0xA0, 0xAF ), _DEC_WS_38BE7619_Headers, 0.0, false } ); }
		size_t sPalette = 0;
		for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
			const MX_IMAGE_SECTION_HEADER & ishSect = poPe.Sections()[I];
			if ( !ishSect.SizeOfRawData || ishSect.PointerToRawData >= ui64Total ) { continue; }
			COLORREF crColor;
			if ( ishSect.Characteristics & (MX_IMAGE_SCN_CNT_CODE | MX_IMAGE_SCN_MEM_EXECUTE) ) { crColor = RGB( 0x3B, 0x7D, 0xDD ); }
			else if ( ishSect.Characteristics & MX_IMAGE_SCN_MEM_WRITE ) { crColor = RGB( 0xE0, 0xA4, 0x3C ); }
			else { crColor = s_crPalette[(sPalette++)%std::size( s_crPalette )]; }
			vParts.push_back( { ishSect.PointerToRawData, std::min<uint64_t>( ishSect.SizeOfRawData, ui64Total - ishSect.PointerToRawData ), crColor, SectionNameW( I ), poPe.SectionEntropy( I ), true } );
		}
		uint64_t ui64CertStart = 0, ui64CertEnd = 0;
		if ( poPe.HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) ) {
			ui64CertStart = poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
			ui64CertEnd = std::min<uint64_t>( ui64CertStart + poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size, ui64Total );
			if ( ui64CertStart < ui64CertEnd ) { vParts.push_back( { ui64CertStart, ui64CertEnd - ui64CertStart, RGB( 0xD4, 0xAF, 0x37 ), _DEC_WS_951720A7_Certificates, 0.0, false } ); }
		}
		if ( poPe.OverlaySize() ) {
			uint64_t ui64Start = poPe.OverlayOffset();
			const uint64_t ui64End = ui64Start + poPe.OverlaySize();
			if ( ui64CertStart < ui64CertEnd && ui64CertStart <= ui64Start && ui64CertEnd > ui64Start ) { ui64Start = ui64CertEnd; }
			if ( ui64Start < ui64End ) { vParts.push_back( { ui64Start, ui64End - ui64Start, RGB( 0xBE, 0xBE, 0xBE ), _DEC_WS_76420522_Overlay, 0.0, false } ); }
		}
		std::stable_sort( vParts.begin(), vParts.end(), []( const MX_PART &_pA, const MX_PART &_pB ) { return _pA.ui64Start < _pB.ui64Start; } );

		std::vector<CPeLayoutBar::MX_SEGMENT> vSegments;
		uint64_t ui64Prev = 0;
		for ( auto & aPart : vParts ) {
			uint64_t ui64Start = std::max( aPart.ui64Start, ui64Prev );
			const uint64_t ui64End = aPart.ui64Start + aPart.ui64Size;
			if ( ui64Start >= ui64End ) { continue; }
			CPeLayoutBar::MX_SEGMENT sSeg;
			sSeg.ui64Start = ui64Start;
			sSeg.ui64Size = ui64End - ui64Start;
			sSeg.crColor = aPart.crColor;
			sSeg.swsLabel = aPart.swsLabel;
			sSeg.swsDetails = aPart.swsLabel;
			sSeg.swsDetails += _DEC_WS_7857BD3E____;
			sSeg.swsDetails += CPeFormat::Hex( ui64Start, 8 );
			sSeg.swsDetails += _DEC_WS_DC48E5D5____;
			sSeg.swsDetails += CPeFormat::Hex( ui64End - 1, 8 );
			sSeg.swsDetails += _DEC_WS_60FC62FC____;
			sSeg.swsDetails += CPeFormat::SizeText( sSeg.ui64Size );
			if ( aPart.bEntropy ) {
				sSeg.swsDetails += _DEC_WS_88A925E2____entropy_;
				sSeg.swsDetails += CPeFormat::Fixed( aPart.dEntropy, 2 );
			}
			vSegments.push_back( sSeg );
			ui64Prev = ui64End;
		}

		CPeLayoutBar * plbBar = new( std::nothrow ) CPeLayoutBar( ChildLayout( m_wNextId++ ), this );
		if ( !plbBar ) { throw std::bad_alloc(); }
		plbBar->SetSegments( vSegments, ui64Total, CPeFormat::Hex( 0, 8 ), _DEC_WS_6B0575A5_EOF_ + CPeFormat::Hex( ui64Total, 8 ), _DEC_WS_386FD084_Hover_over_the_bar_to_see_the_details_of_each_part_ );
		MX_BLOCK bBlock;
		bBlock.btType = MX_BT_CONTROL;
		bBlock.vControls.push_back( plbBar );
		bBlock.vWide.push_back( true );
		m_vBlocks.push_back( bBlock );
	}

	/**
	 * Adds the quick-analysis expanders.
	 **/
	void CPeOverviewPage::BuildAnalysis() {
		const CPeObject & poPe = (*m_ppoPeObject);
		AddHeading( _DEC_WS_7E4E5F66_Quick_analysis );
		const CSecureWString swsYes = _DEC_WS_4DAA7349_Yes;
		const CSecureWString swsNo = _DEC_WS_F22E0CBD_No;

		{
			std::vector<CPeExpander::MX_LINE> vLines;
			size_t sOn = 0, sTotal = 0;
			auto fAdd = [&]( const CSecureWString &_swsLabel, bool _bOn, const CSecureWString &_swsValue = CSecureWString() ) {
				++sTotal;
				if ( _bOn ) { ++sOn; }
				vLines.push_back( { _bOn ? MX_S_GOOD : MX_S_NEUTRAL, _swsLabel, _swsValue.empty() ? (_bOn ? swsYes : swsNo) : _swsValue } );
			};
			const uint16_t ui16Dll = poPe.DllCharacteristics();
			const bool bRelocs = poPe.HasRelocDesc() && !(poPe.CoffHeader().Characteristics & MX_IMAGE_FILE_RELOCS_STRIPPED);
			const bool bAslr = (ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE) != 0;
			fAdd( _DEC_WS_37A6DEEB_ASLR__dynamic_base_, bAslr && bRelocs, (bAslr && !bRelocs) ? _DEC_WS_893B65F6_Flag_set__but_no_relocations : CSecureWString() );
			if ( poPe.Is64() ) { fAdd( _DEC_WS_0B7A4E25_High_entropy_ASLR, (ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA) != 0 ); }
			fAdd( _DEC_WS_B0CD9E05_DEP__NX_compatible_, (ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_NX_COMPAT) != 0 );
			fAdd( _DEC_WS_387883AC_Control_Flow_Guard, (ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_GUARD_CF) && (poPe.GuardFlags() & 0x100) );
			fAdd( _DEC_WS_E1957A37_CET_shadow_stack_compatible, (poPe.ExDllCharacteristics() & 0x1) != 0 );
			fAdd( _DEC_WS_97A123EA_Security_cookie___GS_, poPe.SecurityCookie() != 0 );
			if ( !poPe.Is64() ) {
				if ( ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_NO_SEH ) { vLines.push_back( { MX_S_NEUTRAL, _DEC_WS_CD80977C_SafeSEH, _DEC_WS_EA0D3DC5_Not_needed__no_SEH_ } ); }
				else { fAdd( _DEC_WS_CD80977C_SafeSEH, poPe.SafeSehCount() != 0, poPe.SafeSehCount() ? CPeFormat::Dec( poPe.SafeSehCount() ) + _DEC_WS_FF92AF77__handlers : CSecureWString() ); }
			}
			fAdd( _DEC_WS_5C53CF3B_Force_integrity_checks, (ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY) != 0 );
			fAdd( _DEC_WS_7B22908D_AppContainer, (ui16Dll & MX_IMAGE_DLLCHARACTERISTICS_APPCONTAINER) != 0 );
			fAdd( _DEC_WS_E97C4949_Authenticode_signature, poPe.Certificates().size() != 0, poPe.Certificates().size() ? _DEC_WS_29788CC4_Present__not_verified_ : CSecureWString() );
			AddExpander( _DEC_WS_CCD2481F_Security_and_mitigation_flags, CPeFormat::Dec( sOn ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( sTotal ) + _DEC_WS_51C1D9C5__enabled,
				sOn == sTotal ? MX_S_GOOD : (sOn * 2 >= sTotal ? MX_S_WARNING : MX_S_BAD), vLines );
		}

		{
			std::vector<CPeExpander::MX_LINE> vLines;
			const uint32_t ui32Dlls = poPe.ImportDllCount();
			const uint64_t ui64Funcs = poPe.ImportFunctionCount();
			vLines.push_back( { MX_S_NONE, _DEC_WS_D80C535B_Imported_DLLs, CPeFormat::Dec( ui32Dlls ) } );
			vLines.push_back( { MX_S_NONE, _DEC_WS_4656C391_Imported_functions, CPeFormat::Dec( ui64Funcs ) } );
			vLines.push_back( { MX_S_NONE, _DEC_WS_1FD837DA_Delay_loaded_DLLs, CPeFormat::Dec( poPe.DelayImportDllCount() ) } );
			vLines.push_back( { MX_S_NONE, _DEC_WS_D538DBF5_Bound_imports, poPe.HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT ) ? swsYes : swsNo } );
			vLines.push_back( { MX_S_NONE, _DEC_WS_B950CF6A_Exported_functions, CPeFormat::Dec( poPe.ExportCount() ) } );
			vLines.push_back( { MX_S_NONE, _DEC_WS_988C1686_Exported_names, CPeFormat::Dec( poPe.ExportNameCount() ) } );
			if ( poPe.ExportCount() ) {
				std::string sName;
				poPe.GetExportDllName( sName );
				if ( sName.size() ) { vLines.push_back( { MX_S_NONE, _DEC_WS_24F63FFF_Export_DLL_name, CPeFormat::Wide( sName ) } ); }
			}
			vLines.push_back( { poPe.TlsCallbackCount() ? MX_S_WARNING : MX_S_NONE, _DEC_WS_725CFECD_TLS_callbacks, CPeFormat::Dec( poPe.TlsCallbackCount() ) } );
			CSecureWString swsSummary = CPeFormat::Dec( ui64Funcs ) + _DEC_WS_AE1B593D__imports_from_ + CPeFormat::Dec( ui32Dlls ) + (ui32Dlls == 1 ? _DEC_WS_D543588C__DLL : _DEC_WS_FFD54358__DLLs);
			swsSummary += _DEC_WS_43865999___ + CPeFormat::Dec( poPe.ExportCount() ) + (poPe.ExportCount() == 1 ? _DEC_WS_A19F51D5__export : _DEC_WS_ED167601__exports);
			AddExpander( _DEC_WS_F6F61213_Imported_and_exported_functions, swsSummary, MX_S_NONE, vLines );
		}

		{
			std::vector<CPeExpander::MX_LINE> vLines;
			const auto & vCerts = poPe.Certificates();
			for ( size_t I = 0; I < vCerts.size(); ++I ) {
				CSecureWString swsType;
				switch ( vCerts[I].ui16Type ) {
					case 1 : { swsType = _DEC_WS_D465C30B_X_509_certificate; break; }
					case 2 : { swsType = _DEC_WS_1D1C09AC_PKCS__7_SignedData; break; }
					case 3 : { swsType = _DEC_WS_B4D48994_Reserved; break; }
					case 4 : { swsType = _DEC_WS_0641317E_Terminal_Server_protocol_stack; break; }
					default : { swsType = _DEC_WS_F273C258_Unknown_type_ + CPeFormat::Hex( vCerts[I].ui16Type, 4 ); }
				}
				CSecureWString swsLabel = _DEC_WS_BEEE9AD2_Entry_ + CPeFormat::Dec( I + 1 ) + _DEC_WS_5F1EEC4E___ + swsType;
				CSecureWString swsValue = _DEC_WS_F922A068_Revision_ + CPeFormat::Version2( vCerts[I].ui16Revision >> 8, vCerts[I].ui16Revision & 0xFF );
				swsValue += _DEC_WS_43865999___ + CPeFormat::SizeText( vCerts[I].ui32Length ) + _DEC_WS_B85E4D0F__at_ + CPeFormat::Hex( vCerts[I].ui64FileOffset, 8 );
				vLines.push_back( { MX_S_GOOD, swsLabel, swsValue } );
			}
			if ( vCerts.size() ) { vLines.push_back( { MX_S_NEUTRAL, _DEC_WS_7698F27F_The_signature_is_not_verified_by_PE_Works_, CSecureWString() } ); }
			else { vLines.push_back( { MX_S_NEUTRAL, _DEC_WS_A720B26C_The_file_has_no_certificate_table_, CSecureWString() } ); }
			AddExpander( _DEC_WS_E5C47694_Digital_signature_information,
				vCerts.size() ? (_DEC_WS_70413C21_Signed__ + CPeFormat::Dec( vCerts.size() ) + (vCerts.size() == 1 ? _DEC_WS_238D6001__entry_ : _DEC_WS_7A49F009__entries_)) : _DEC_WS_A8FDCE86_Not_signed,
				vCerts.size() ? MX_S_GOOD : MX_S_NEUTRAL, vLines );
		}

		{
			std::vector<CPeExpander::MX_LINE> vLines;
			size_t sErrors = 0, sWarnings = 0;
			for ( auto & aFinding : poPe.Findings() ) {
				MX_STATUS sStatus = MX_S_NEUTRAL;
				if ( aFinding.fsSeverity == CPeObject::MX_FS_ERROR ) {
					sStatus = MX_S_BAD;
					++sErrors;
				}
				else if ( aFinding.fsSeverity == CPeObject::MX_FS_WARNING ) {
					sStatus = MX_S_WARNING;
					++sWarnings;
				}
				vLines.push_back( { sStatus, FindingText( aFinding ), CSecureWString() } );
			}
			if ( vLines.empty() ) { vLines.push_back( { MX_S_GOOD, _DEC_WS_42A9AB3A_No_problems_were_found_, CSecureWString() } ); }
			CSecureWString swsSummary;
			MX_STATUS sSummary = MX_S_GOOD;
			if ( sErrors || sWarnings ) {
				swsSummary = CPeFormat::Dec( sErrors ) + (sErrors == 1 ? _DEC_WS_2D91EFF9__error : _DEC_WS_DF42145C__errors);
				swsSummary += _DEC_WS_43865999___ + CPeFormat::Dec( sWarnings ) + (sWarnings == 1 ? _DEC_WS_4176FE87__warning : _DEC_WS_6893AF76__warnings);
				sSummary = sErrors ? MX_S_BAD : MX_S_WARNING;
			}
			else { swsSummary = _DEC_WS_521B6862_No_problems_found; }
			AddExpander( _DEC_WS_BB1AC994_Structural_validation_results, swsSummary, sSummary, vLines );
		}
	}

	/**
	 * Gets the top of the first block (below the title, subtitle, and badges).
	 *
	 * \return Returns the top of the first block in content coordinates.
	 **/
	int CPeOverviewPage::HeaderBottom() const {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 10 ) + FontHeight( MX_F_SMALL ) + Scale( 8 ) + Scale( 12 );
	}

	/**
	 * Gets the width of the content area (the client width without the margins, capped for readability).
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeOverviewPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 120 ), Scale( 1400 ) );
	}

	/**
	 * Describes the kind of file (DLL, driver, executable, etc.).
	 *
	 * \return Returns the description.
	 **/
	CSecureWString CPeOverviewPage::FileKind() const {
		const uint16_t ui16Chars = m_ppoPeObject->CoffHeader().Characteristics;
		const uint16_t ui16Sub = m_ppoPeObject->Subsystem();
		if ( ui16Sub >= MX_IMAGE_SUBSYSTEM_EFI_APPLICATION && ui16Sub <= MX_IMAGE_SUBSYSTEM_EFI_ROM ) { return _DEC_WS_48DE5F52_EFI_image; }
		if ( (ui16Chars & MX_IMAGE_FILE_SYSTEM) || (ui16Sub == MX_IMAGE_SUBSYSTEM_NATIVE && (m_ppoPeObject->DllCharacteristics() & MX_IMAGE_DLLCHARACTERISTICS_WDM_DRIVER)) ) { return _DEC_WS_16CA79EF_Driver; }
		if ( ui16Chars & MX_IMAGE_FILE_DLL ) { return _DEC_WS_AB74F1BC_DLL; }
		if ( ui16Chars & MX_IMAGE_FILE_EXECUTABLE_IMAGE ) { return _DEC_WS_99D3D9D1_Executable; }
		return _DEC_WS_04FC2B5B_Image;
	}

	/**
	 * Guesses the compiler or linker that built the file.
	 *
	 * \param _swsNote Receives a note (such as a packer), or an empty string.
	 * \param _sStatus Receives the status of the note.
	 * \return Returns the guess.
	 **/
	CSecureWString CPeOverviewPage::Toolchain( CSecureWString &_swsNote, MX_STATUS &_sStatus ) const {
		const CPeObject & poPe = (*m_ppoPeObject);
		_swsNote.clear();
		_sStatus = MX_S_NONE;
		bool bDelphi = false, bGnu = false;
		for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
			const CSecureWString swsName = SectionNameW( I );
			auto fIs = [&]( const CSecureWString &_swsTest ) { return ::CompareStringOrdinal( swsName.c_str(), int( swsName.size() ), _swsTest.c_str(), int( _swsTest.size() ), TRUE ) == CSTR_EQUAL; };
			if ( _swsNote.empty() ) {
				if ( fIs( _DEC_WS_E590E9CC_UPX0 ) || fIs( _DEC_WS_9297D95A_UPX1 ) ) { _swsNote = _DEC_WS_4A3DB1DB_UPX; }
				else if ( fIs( _DEC_WS_C9AE5A60__aspack ) || fIs( _DEC_WS_A481B767__adata ) ) { _swsNote = _DEC_WS_1CDDE370_ASPack; }
				else if ( fIs( _DEC_WS_BF6E8811__vmp0 ) || fIs( _DEC_WS_C869B887__vmp1 ) ) { _swsNote = _DEC_WS_987DEDCE_VMProtect; }
				else if ( fIs( _DEC_WS_91E20E23__themida ) || fIs( _DEC_WS_EC16C3B1__winlice ) ) { _swsNote = _DEC_WS_9D7CE664_Themida___WinLicense; }
				else if ( fIs( _DEC_WS_3D4A7A4C__enigma1 ) || fIs( _DEC_WS_A4432BF6__enigma2 ) ) { _swsNote = _DEC_WS_289D15EA_Enigma_Protector; }
				else if ( fIs( _DEC_WS_F49569D0_MPRESS1 ) || fIs( _DEC_WS_6D9C386A_MPRESS2 ) ) { _swsNote = _DEC_WS_4EB6F101_MPRESS; }
				else if ( fIs( _DEC_WS_8DCE8602__petite ) ) { _swsNote = _DEC_WS_394EBF28_Petite; }
				else if ( fIs( _DEC_WS_3C7B791B__nsp0 ) || fIs( _DEC_WS_4B7C498D__nsp1 ) ) { _swsNote = _DEC_WS_2C4A7EA1_NsPack; }
			}
			if ( fIs( _DEC_WS_4180DD2C_CODE ) || fIs( _DEC_WS_0289A802__itext ) ) { bDelphi = true; }
			if ( fIs( _DEC_WS_F7FE9EB3__CRT ) || fIs( _DEC_WS_94F1FCA6__idata ) || fIs( _DEC_WS_3215C3B0__tls ) || fIs( _DEC_WS_1874A425__debug_info ) ) { bGnu = true; }
		}
		if ( !_swsNote.empty() ) { _sStatus = MX_S_WARNING; }

		const uint32_t ui32Major = poPe.WinHeader().MajorLinkerVersion;
		const uint32_t ui32Minor = poPe.WinHeader().MinorLinkerVersion;
		if ( poPe.IsDotNet() && !poPe.HasRichHeader() ) { return _DEC_WS_C5EF1635__NET_compiler; }
		if ( poPe.HasRichHeader() ) {
			CSecureWString swsVs;
			switch ( ui32Major ) {
				case 14 : {
					if ( ui32Minor < 10 ) { swsVs = _DEC_WS_89440227_Visual_Studio_2015; }
					else if ( ui32Minor < 20 ) { swsVs = _DEC_WS_674A630B_Visual_Studio_2017; }
					else if ( ui32Minor < 30 ) { swsVs = _DEC_WS_80F24E0C_Visual_Studio_2019; }
					else if ( ui32Minor < 50 ) { swsVs = _DEC_WS_3C0DC447_Visual_Studio_2022; }
					else { swsVs = _DEC_WS_3B60005E_Visual_Studio_2026; }
					break;
				}
				case 12 : { swsVs = _DEC_WS_6027A712_Visual_Studio_2013; break; }
				case 11 : { swsVs = _DEC_WS_17209784_Visual_Studio_2012; break; }
				case 10 : { swsVs = _DEC_WS_F92EF6A8_Visual_Studio_2010; break; }
				case 9 : { swsVs = _DEC_WS_EEEE4FDB_Visual_Studio_2008; break; }
				case 8 : { swsVs = _DEC_WS_905F3366_Visual_Studio_2005; break; }
				case 7 : { swsVs = ui32Minor >= 10 ? _DEC_WS_75A77DC7_Visual_Studio__NET_2003 : _DEC_WS_02A04D51_Visual_Studio__NET_2002; break; }
				case 6 : { swsVs = _DEC_WS_75FDB821_Visual_C___6; break; }
				default : {}
			}
			return swsVs.empty() ? _DEC_WS_D20DF9F7_Microsoft_linker : (_DEC_WS_7E747168_Microsoft_linker__ + swsVs + CSecureWString( 1, L')' ));
		}
		if ( bDelphi ) { return _DEC_WS_0FF0DDDE_Embarcadero_Delphi___C__Builder; }
		if ( ui32Major == 2 && bGnu ) { return _DEC_WS_94474EE1_GNU_ld__MinGW___GCC_; }
		if ( ui32Major == 14 ) { return _DEC_WS_54BD5EDF_Microsoft_compatible_linker__no_Rich_header_; }
		return _DEC_WS_50DB46EA_Unknown_toolchain;
	}

	/**
	 * Describes a validation finding.
	 *
	 * \param _vfFinding The finding.
	 * \return Returns the description.
	 **/
	CSecureWString CPeOverviewPage::FindingText( const CPeObject::MX_VALIDATION_FINDING &_vfFinding ) const {
		const CSecureWString swsSect = SectionNameW( _vfFinding.ui32Index );
		switch ( _vfFinding.fFinding ) {
			case CPeObject::MX_F_CHECKSUM_MISMATCH : {
				return _DEC_WS_561DB84D_The_stored_checksum__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_D66ED657___does_not_match_the_computed_checksum__ + CPeFormat::Hex( _vfFinding.ui64Value1, 8 ) + CSecureWString( 1, L')' );
			}
			case CPeObject::MX_F_CHECKSUM_ZERO : { return _DEC_WS_F9FF40DA_No_checksum_is_stored__normal_for_most_user_mode_files__; }
			case CPeObject::MX_F_ENTRY_OUTSIDE_SECTIONS : { return _DEC_WS_6429BAA8_The_entry_point__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_BA1E93BF___is_not_inside_any_section_; }
			case CPeObject::MX_F_ENTRY_NOT_EXECUTABLE : { return _DEC_WS_6429BAA8_The_entry_point__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_FA0B6275___is_in_ + swsSect + _DEC_WS_24B0D0F5___which_is_not_executable_; }
			case CPeObject::MX_F_SECTION_BEYOND_EOF : { return _DEC_WS_AFDA9142_The_raw_data_of_ + swsSect + _DEC_WS_93774A2A__ends_at_ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_DCD7EEA9___past_the_end_of_the_file_; }
			case CPeObject::MX_F_SECTION_RAW_OVERLAP : { return _DEC_WS_AFDA9142_The_raw_data_of_ + swsSect + _DEC_WS_8BAF2000__overlaps_that_of_ + SectionNameW( size_t( _vfFinding.ui64Value0 ) ) + CSecureWString( 1, L'.' ); }
			case CPeObject::MX_F_SECTION_VA_OVERLAP : { return _DEC_WS_D024834E_The_memory_of_ + swsSect + _DEC_WS_8BAF2000__overlaps_that_of_ + SectionNameW( size_t( _vfFinding.ui64Value0 ) ) + CSecureWString( 1, L'.' ); }
			case CPeObject::MX_F_SECTION_RAW_MISALIGNED : { return _DEC_WS_AFDA9142_The_raw_data_of_ + swsSect + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_5A70D1F6___is_not_aligned_to_FileAlignment_; }
			case CPeObject::MX_F_SECTION_VA_MISALIGNED : { return _DEC_WS_C0C94353_The_address_of_ + swsSect + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_51578D07___is_not_aligned_to_SectionAlignment_; }
			case CPeObject::MX_F_SECTION_WRITE_EXECUTE : { return swsSect + _DEC_WS_0D8C0747__is_both_writable_and_executable_; }
			case CPeObject::MX_F_SIZE_OF_IMAGE : { return _DEC_WS_BB54D3F7_SizeOfImage__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_EE8EE99B___should_be_ + CPeFormat::Hex( _vfFinding.ui64Value1, 8 ) + CSecureWString( 1, L'.' ); }
			case CPeObject::MX_F_SIZE_OF_HEADERS : {
				if ( _vfFinding.fsSeverity == CPeObject::MX_FS_ERROR ) { return _DEC_WS_E628AAC7_SizeOfHeaders__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_0449FDCE___is_smaller_than_the_headers__ + CPeFormat::Hex( _vfFinding.ui64Value1, 8 ) + _DEC_WS_D94980DB___; }
				return _DEC_WS_E628AAC7_SizeOfHeaders__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_5A70D1F6___is_not_aligned_to_FileAlignment_;
			}
			case CPeObject::MX_F_FILE_ALIGNMENT : { return _DEC_WS_D91307D5_FileAlignment__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_07C20A45___is_not_a_power_of_2_between_512_and_65_536_; }
			case CPeObject::MX_F_SECTION_ALIGNMENT : { return _DEC_WS_28C86012_SectionAlignment__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_10DB4C9F___is_invalid_or_smaller_than_FileAlignment_; }
			case CPeObject::MX_F_DIRECTORY_OUTSIDE : { return _DEC_WS_000B625B_The_ + CPeFormat::DirectoryName( _vfFinding.ui32Index ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_950BDFF6___extends_past_SizeOfImage_; }
			case CPeObject::MX_F_CERTIFICATE_OUTSIDE : { return _DEC_WS_B937D598_The_certificate_table__ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + _DEC_WS_3C695646___extends_past_the_end_of_the_file_; }
			case CPeObject::MX_F_OVERLAY : { return CPeFormat::SizeText( _vfFinding.ui64Value1 ) + _DEC_WS_B3BAE34F__of_data_follow_the_last_section_at_ + CPeFormat::Hex( _vfFinding.ui64Value0, 8 ) + CSecureWString( 1, L'.' ); }
			case CPeObject::MX_F_NO_SECTIONS : { return _DEC_WS_C47C99E7_The_file_has_no_sections_; }
			default : { return _DEC_WS_A2EDD253_Unknown_finding_; }
		}
	}

	/**
	 * Gets the name of a section as UTF-16.
	 *
	 * \param _sIdx The index of the section.
	 * \return Returns the name.
	 **/
	CSecureWString CPeOverviewPage::SectionNameW( size_t _sIdx ) const {
		CSecureWString swsName = CPeFormat::Wide( m_ppoPeObject->SectionName( _sIdx ) );
		if ( swsName.empty() ) { swsName = _DEC_WS_20822180_Section_ + CPeFormat::Dec( _sIdx ); }
		return swsName;
	}

	/**
	 * Draws the control.
	 **/
	void CPeOverviewPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		Text( _hDc, m_swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_PATH_ELLIPSIS );
		iY = rSub.bottom + Scale( 10 );
		int iX = iMargin;
		const int iBadgeH = FontHeight( MX_F_SMALL ) + Scale( 8 );
		for ( auto & aBadge : m_vBadges ) {
			const int iW = TextWidth( _hDc, aBadge.swsText.c_str(), MX_F_SMALL ) + Scale( 18 );
			if ( iX + iW > iMargin + iWidth ) { break; }
			LSW_RECT rBadge( iX, iY, iX + iW, iY + iBadgeH );
			const COLORREF crBase = aBadge.sStatus == MX_S_NONE ? cColors.crAccent : StatusColor( aBadge.sStatus );
			FillRoundRect( _hDc, rBadge, iBadgeH / 2, Blend( cColors.crBack, crBase, 0.13 ), Blend( cColors.crBack, crBase, 0.45 ), true );
			Text( _hDc, aBadge.swsText.c_str(), rBadge, MX_F_SMALL, Blend( crBase, cColors.crText, 0.35 ), DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			iX += iW + Scale( 6 );
		}

		for ( auto & aBlock : m_vBlocks ) {
			if ( aBlock.btType != MX_BT_HEADING ) { continue; }
			const int iTop = aBlock.iY - m_iScrollY;
			if ( iTop > _rClient.bottom || iTop + FontHeight( MX_F_HEADING ) < _rClient.top ) { continue; }
			LSW_RECT rHead( iMargin, iTop, iMargin + iWidth, iTop + FontHeight( MX_F_HEADING ) );
			Text( _hDc, aBlock.swsText.c_str(), rHead, MX_F_HEADING, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeOverviewPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeOverviewPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeOverviewPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const int iPage = std::max( int( ClientRect().Height() ) - Scale( 40 ), Scale( 40 ) );
		switch ( _uiKeyCode ) {
			case VK_UP : { SetScrollY( m_iScrollY - Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_DOWN : { SetScrollY( m_iScrollY + Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_PRIOR : { SetScrollY( m_iScrollY - iPage ); return LSW_H_HANDLED; }
			case VK_NEXT : { SetScrollY( m_iScrollY + iPage ); return LSW_H_HANDLED; }
			case VK_HOME : { SetScrollY( 0 ); return LSW_H_HANDLED; }
			case VK_END : { SetScrollY( m_iContentH ); return LSW_H_HANDLED; }
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
