#include "MXDisasmElfSource.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmArm.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/** ELF constants. */
		enum MX_ELF : uint32_t {
			MX_ET_REL													= 1,					/**< A relocatable object. */
			MX_ET_SCE_IOPRELEXEC										= 0xFF80,				/**< A PlayStation 2 IOP module (IRX). */
			MX_EM_386													= 3,					/**< x86. */
			MX_EM_MIPS													= 8,					/**< MIPS. */
			MX_EM_ARM													= 40,					/**< ARM (32-bit). */
			MX_SHT_ARM_ATTRIBUTES										= 0x70000003,			/**< ARM build attributes. */
			MX_EM_X86_64												= 62,					/**< x86-64. */
			MX_PT_LOAD													= 1,					/**< A loadable segment. */
			MX_SHT_SYMTAB												= 2,					/**< A symbol table. */
			MX_SHT_RELA													= 4,					/**< Relocations with addends. */
			MX_SHT_NOTE													= 7,					/**< Notes. */
			MX_SHT_NOBITS												= 8,					/**< A section with no bytes in the file. */
			MX_SHT_REL													= 9,					/**< Relocations. */
			MX_SHT_DYNSYM												= 11,					/**< The dynamic symbol table. */
			MX_SHT_MIPS_REGINFO											= 0x70000006,			/**< MIPS register usage. */
			MX_SHT_MIPS_ABIFLAGS										= 0x7000002A,			/**< MIPS ABI flags. */
			MX_SHF_WRITE												= 1,					/**< Writable. */
			MX_SHF_ALLOC												= 2,					/**< Loaded. */
			MX_SHF_EXECINSTR											= 4,					/**< Executable. */
			MX_SHN_ABS													= 0xFFF1,				/**< An absolute symbol. */
			MX_EF_MIPS_ARCH												= 0xF0000000,			/**< The MIPS architecture level of e_flags. */
			MX_EF_MIPS_MACH												= 0x00FF0000,			/**< The MIPS machine of e_flags. */
			MX_EF_MIPS_MACH_5900										= 0x00920000,			/**< The R5900. */
			MX_IRX_IMPORT												= 0x41E00000,			/**< The first word of an IRX import table. */
			MX_IRX_EXPORT												= 0x41C00000,			/**< The first word of an IRX export table. */
			MX_MIPS_JR_RA												= 0x03E00008,			/**< jr ra. */
		};

	}	// namespace

	CDisasmElfSource::CDisasmElfSource() {
	}
	CDisasmElfSource::~CDisasmElfSource() {
	}

	// == Functions.
	/**
	 * Loads an ELF file.
	 *
	 * \param _vFile The file (taken).
	 * \param _swsName The file name.
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasmElfSource::Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName ) {
		m_vFile.clear();
		m_vRuns.clear();
		m_vSections.clear();
		m_vVuSpaces.clear();
		m_vSymbols.clear();
		m_vImports.clear();
		m_vExports.clear();
		m_vRelocations.clear();
		m_ui64First = m_ui64Size = 0;
		m_ui32Architecture = MX_DA_UNKNOWN;
		try {
			if ( _vFile.size() < 52 ) { return MX_LR_TOO_SMALL; }
			if ( !IsElf( _vFile.data(), _vFile.size() ) ) { return MX_LR_NOT_ELF; }
			m_vFile = std::move( _vFile );
			auto fFail = [&]( uint32_t _ui32Code ) {
				m_vFile.clear();
				m_vRuns.clear();
				m_vSections.clear();
				m_vVuSpaces.clear();
				m_vSymbols.clear();
				m_vImports.clear();
				m_vExports.clear();
				m_vRelocations.clear();
				return _ui32Code;
			};
			const uint8_t ui8Class = m_vFile[4];
			const uint8_t ui8Data = m_vFile[5];
			if ( (ui8Class != 1 && ui8Class != 2) || ui8Data != 1 ) { return fFail( ui8Data == 2 ? MX_LR_UNSUPPORTED_MACHINE : MX_LR_BAD_HEADERS ); }
			m_b64 = ui8Class == 2;
			if ( m_b64 && m_vFile.size() < 64 ) { return fFail( MX_LR_TOO_SMALL ); }
			const uint32_t ui32Type = uint32_t( FileValue( 16, 2 ) );
			const uint32_t ui32Machine = uint32_t( FileValue( 18, 2 ) );
			const uint64_t ui64Entry = m_b64 ? FileValue( 24, 8 ) : FileValue( 24, 4 );
			const uint64_t ui64PhOff = m_b64 ? FileValue( 32, 8 ) : FileValue( 28, 4 );
			const uint64_t ui64ShOff = m_b64 ? FileValue( 40, 8 ) : FileValue( 32, 4 );
			const uint32_t ui32Flags = uint32_t( m_b64 ? FileValue( 48, 4 ) : FileValue( 36, 4 ) );
			const uint32_t ui32PhSize = uint32_t( FileValue( m_b64 ? 54 : 42, 2 ) );
			const uint32_t ui32PhNum = uint32_t( FileValue( m_b64 ? 56 : 44, 2 ) );
			const uint32_t ui32ShSize = uint32_t( FileValue( m_b64 ? 58 : 46, 2 ) );
			const uint32_t ui32ShNum = uint32_t( FileValue( m_b64 ? 60 : 48, 2 ) );
			const uint32_t ui32ShStr = uint32_t( FileValue( m_b64 ? 62 : 50, 2 ) );
			switch ( ui32Machine ) {
				case MX_EM_386 : {
					if ( m_b64 ) { return fFail( MX_LR_BAD_HEADERS ); }
					m_ui32Architecture = MX_DA_X86_32;
					break;
				}
				case MX_EM_X86_64 : {
					m_ui32Architecture = MX_DA_X86_64;
					break;
				}
				case MX_EM_ARM : {
					if ( m_b64 ) { return fFail( MX_LR_UNSUPPORTED_MACHINE ); }
					m_ui32Architecture = MX_DA_ARM_A32;
					break;
				}
				case MX_EM_MIPS : {
					if ( m_b64 ) { return fFail( MX_LR_UNSUPPORTED_MACHINE ); }
					const bool bIop = ui32Type == MX_ET_SCE_IOPRELEXEC || ((ui32Flags & MX_EF_MIPS_ARCH) == 0 && (ui32Flags & MX_EF_MIPS_MACH) != MX_EF_MIPS_MACH_5900);
					m_ui32Architecture = bIop ? MX_DA_MIPS_I : MX_DA_R5900;
					break;
				}
				default : { return fFail( MX_LR_UNSUPPORTED_MACHINE ); }
			}
			const bool bRel = ui32Type == MX_ET_REL;
			m_ui32FileType = ui32Type;

			if ( ui64ShOff && ui32ShNum && ui32ShSize >= (m_b64 ? 64U : 40U) ) {
				for ( uint32_t I = 0; I < ui32ShNum && I < MX_EL_MAX_SECTIONS; ++I ) {
					const uint64_t ui64H = ui64ShOff + uint64_t( I ) * ui32ShSize;
					if ( ui64H + ui32ShSize > m_vFile.size() ) { break; }
					MX_SECTION sSec;
					sSec.ui32Type = uint32_t( FileValue( ui64H + 4, 4 ) );
					sSec.ui64Flags = m_b64 ? FileValue( ui64H + 8, 8 ) : FileValue( ui64H + 8, 4 );
					sSec.ui64Address = m_b64 ? FileValue( ui64H + 16, 8 ) : FileValue( ui64H + 12, 4 );
					sSec.ui64FileOffset = m_b64 ? FileValue( ui64H + 24, 8 ) : FileValue( ui64H + 16, 4 );
					sSec.ui64Size = m_b64 ? FileValue( ui64H + 32, 8 ) : FileValue( ui64H + 20, 4 );
					sSec.ui32Link = uint32_t( FileValue( ui64H + (m_b64 ? 40 : 24), 4 ) );
					sSec.ui32Info = uint32_t( FileValue( ui64H + (m_b64 ? 44 : 28), 4 ) );
					sSec.ui64EntrySize = m_b64 ? FileValue( ui64H + 56, 8 ) : FileValue( ui64H + 36, 4 );
					m_vSections.push_back( sSec );
				}
				std::vector<uint32_t> vNameOffsets;
				for ( uint32_t I = 0; I < m_vSections.size(); ++I ) {
					const uint64_t ui64H = ui64ShOff + uint64_t( I ) * ui32ShSize;
					vNameOffsets.push_back( uint32_t( FileValue( ui64H, 4 ) ) );
				}
				if ( ui32ShStr < m_vSections.size() ) {
					const MX_SECTION & sStr = m_vSections[ui32ShStr];
					for ( size_t I = 0; I < m_vSections.size(); ++I ) {
						if ( vNameOffsets[I] < sStr.ui64Size ) { m_vSections[I].swsName = FileString( sStr.ui64FileOffset + vNameOffsets[I], size_t( std::min<uint64_t>( sStr.ui64Size - vNameOffsets[I], 256 ) ) ); }
					}
				}
			}
			if ( bRel ) {
				uint64_t ui64Next = 0;
				for ( auto & sSec : m_vSections ) {
					if ( !(sSec.ui64Flags & MX_SHF_ALLOC) || !sSec.ui64Size ) { continue; }
					ui64Next = (ui64Next + 15) & ~uint64_t( 15 );
					sSec.ui64Address = ui64Next;
					ui64Next += sSec.ui64Size;
				}
			}

			if ( ui64PhOff && ui32PhNum && ui32PhSize >= (m_b64 ? 56U : 32U) && !bRel ) {
				for ( uint32_t I = 0; I < ui32PhNum && I < MX_EL_MAX_SEGMENTS; ++I ) {
					const uint64_t ui64H = ui64PhOff + uint64_t( I ) * ui32PhSize;
					if ( ui64H + ui32PhSize > m_vFile.size() ) { break; }
					if ( FileValue( ui64H, 4 ) != MX_PT_LOAD ) { continue; }
					MX_RUN rRun;
					rRun.ui64FileOffset = m_b64 ? FileValue( ui64H + 8, 8 ) : FileValue( ui64H + 4, 4 );
					rRun.ui64Address = m_b64 ? FileValue( ui64H + 16, 8 ) : FileValue( ui64H + 8, 4 );
					rRun.ui64FileSize = m_b64 ? FileValue( ui64H + 32, 8 ) : FileValue( ui64H + 16, 4 );
					rRun.ui64Size = m_b64 ? FileValue( ui64H + 40, 8 ) : FileValue( ui64H + 20, 4 );
					if ( !rRun.ui64Size ) { continue; }
					bool bMetadata = false;
					for ( const auto & sSec : m_vSections ) {
						if ( !(sSec.ui64Flags & MX_SHF_ALLOC) || !sSec.ui64Size || sSec.ui64Address < rRun.ui64Address || sSec.ui64Address - rRun.ui64Address >= rRun.ui64Size ) { continue; }
						const bool bMeta = sSec.ui32Type == MX_SHT_NOTE || sSec.ui32Type == MX_SHT_MIPS_REGINFO || sSec.ui32Type == MX_SHT_MIPS_ABIFLAGS;
						if ( !bMeta ) {
							bMetadata = false;
							break;
						}
						bMetadata = true;
					}
					if ( bMetadata ) { continue; }
					rRun.ui64FileSize = std::min( rRun.ui64FileSize, rRun.ui64Size );
					if ( rRun.ui64FileOffset >= m_vFile.size() ) { rRun.ui64FileSize = 0; }
					else { rRun.ui64FileSize = std::min<uint64_t>( rRun.ui64FileSize, m_vFile.size() - rRun.ui64FileOffset ); }
					m_vRuns.push_back( rRun );
				}
			}
			if ( m_vRuns.empty() ) {
				for ( const auto & sSec : m_vSections ) {
					if ( !(sSec.ui64Flags & MX_SHF_ALLOC) || !sSec.ui64Size ) { continue; }
					MX_RUN rRun;
					rRun.ui64Address = sSec.ui64Address;
					rRun.ui64Size = sSec.ui64Size;
					rRun.ui64FileOffset = sSec.ui64FileOffset;
					rRun.ui64FileSize = (sSec.ui32Type == MX_SHT_NOBITS || sSec.ui64FileOffset >= m_vFile.size()) ? 0 : std::min<uint64_t>( sSec.ui64Size, m_vFile.size() - sSec.ui64FileOffset );
					m_vRuns.push_back( rRun );
				}
			}
			std::sort( m_vRuns.begin(), m_vRuns.end(), []( const MX_RUN &_rL, const MX_RUN &_rR ) { return _rL.ui64Address < _rR.ui64Address; } );
			for ( size_t I = 0; I + 1 < m_vRuns.size(); ++I ) {
				if ( m_vRuns[I].ui64Address + m_vRuns[I].ui64Size > m_vRuns[I+1].ui64Address ) {
					m_vRuns[I].ui64Size = m_vRuns[I+1].ui64Address - m_vRuns[I].ui64Address;
					m_vRuns[I].ui64FileSize = std::min( m_vRuns[I].ui64FileSize, m_vRuns[I].ui64Size );
				}
			}
			m_vRuns.erase( std::remove_if( m_vRuns.begin(), m_vRuns.end(), []( const MX_RUN &_rR ) { return !_rR.ui64Size; } ), m_vRuns.end() );
			if ( m_vRuns.empty() ) { return fFail( MX_LR_NOTHING_LOADED ); }
			size_t sAnchor = 0;
			for ( size_t I = 0; I < m_vRuns.size(); ++I ) {
				if ( ui64Entry >= m_vRuns[I].ui64Address && ui64Entry - m_vRuns[I].ui64Address < m_vRuns[I].ui64Size ) {
					sAnchor = I;
					break;
				}
			}
			const uint64_t ui64AnchorStart = m_vRuns[sAnchor].ui64Address;
			std::vector<MX_RUN> vKept;
			for ( const auto & rRun : m_vRuns ) {
				if ( rRun.ui64Address + rRun.ui64Size < rRun.ui64Address ) { continue; }
				const uint64_t ui64Lo = std::min( rRun.ui64Address, ui64AnchorStart );
				const uint64_t ui64Hi = std::max( rRun.ui64Address + rRun.ui64Size, ui64AnchorStart + m_vRuns[sAnchor].ui64Size );
				if ( ui64Hi - ui64Lo <= MX_EL_MAX_SPAN ) { vKept.push_back( rRun ); }
			}
			m_vRuns = std::move( vKept );
			if ( m_vRuns.empty() ) { return fFail( MX_LR_BAD_HEADERS ); }
			m_ui64First = m_vRuns.front().ui64Address;
			m_ui64Size = m_vRuns.back().ui64Address + m_vRuns.back().ui64Size - m_ui64First;
			m_swsName = _swsName;

			const uint64_t ui64Last = m_ui64First + m_ui64Size;
			auto fInSpace = [&]( uint64_t _ui64A ) { return _ui64A >= m_ui64First && _ui64A < ui64Last; };
			const bool bArm = m_ui32Architecture == MX_DA_ARM_A32;
			std::vector<std::pair<uint64_t, wchar_t>> vMapping;
			if ( bArm ) {
				m_ui32Model = 0;
				for ( const auto & sSec : m_vSections ) {
					if ( sSec.ui32Type == MX_SHT_ARM_ATTRIBUTES ) { m_ui32Model = ArmModel( sSec.ui64FileOffset, sSec.ui64Size ); }
				}
			}
			for ( const auto & sSec : m_vSections ) {
				if ( sSec.ui32Type != MX_SHT_SYMTAB && sSec.ui32Type != MX_SHT_DYNSYM ) { continue; }
				const uint32_t ui32EntSize = m_b64 ? 24 : 16;
				if ( sSec.ui32Link >= m_vSections.size() || sSec.ui64FileOffset >= m_vFile.size() ) { continue; }
				const MX_SECTION & sStr = m_vSections[sSec.ui32Link];
				const uint64_t ui64Count = std::min<uint64_t>( std::min<uint64_t>( sSec.ui64Size, m_vFile.size() - sSec.ui64FileOffset ) / ui32EntSize, MX_EL_MAX_SYMBOLS );
				for ( uint64_t I = 1; I < ui64Count && m_vSymbols.size() < MX_EL_MAX_SYMBOLS; ++I ) {
					const uint64_t ui64S = sSec.ui64FileOffset + I * ui32EntSize;
					const uint32_t ui32Name = uint32_t( FileValue( ui64S, 4 ) );
					const uint8_t ui8Info = uint8_t( FileValue( ui64S + (m_b64 ? 4 : 12), 1 ) );
					const uint32_t ui32Shndx = uint32_t( FileValue( ui64S + (m_b64 ? 6 : 14), 2 ) );
					uint64_t ui64Value = m_b64 ? FileValue( ui64S + 8, 8 ) : FileValue( ui64S + 4, 4 );
					const uint8_t ui8SymType = ui8Info & 0xF;
					const uint8_t ui8Bind = ui8Info >> 4;
					if ( !ui32Shndx || ui8SymType >= 3 || ui32Name >= sStr.ui64Size ) { continue; }
					if ( ui32Shndx != MX_SHN_ABS && ui32Shndx < m_vSections.size() && bRel ) { ui64Value += m_vSections[ui32Shndx].ui64Address; }
					uint32_t ui32Mode = 0;
					if ( bArm && ui8SymType == 2 && (ui64Value & 1) ) {
						ui64Value &= ~uint64_t( 1 );
						ui32Mode = MX_DM_THUMB;
					}
					if ( !fInSpace( ui64Value ) ) { continue; }
					CSecureWString swsName = FileString( sStr.ui64FileOffset + ui32Name, 512 );
					if ( bArm && swsName.size() >= 2 && swsName[0] == L'$' && (swsName[1] == L'a' || swsName[1] == L't' || swsName[1] == L'd') && (swsName.size() == 2 || swsName[2] == L'.') ) {
						if ( vMapping.size() < MX_EL_MAX_SYMBOLS ) { vMapping.emplace_back( ui64Value, wchar_t( swsName[1] ) ); }
						continue;
					}
					if ( swsName.empty() || swsName[0] == L'.' || swsName[0] == L'$' ) { continue; }
					const bool bExec = ui32Shndx < m_vSections.size() && (m_vSections[ui32Shndx].ui64Flags & MX_SHF_EXECINSTR);
					MX_SYMBOL sSym;
					sSym.swsName = swsName;
					sSym.ui64Address = ui64Value;
					sSym.ui32Mode = (bArm && ui8SymType == 0 && bExec) ? UINT32_MAX : ui32Mode;
					if ( ui8SymType == 2 || (ui8SymType == 0 && bExec && ui8Bind != 0) ) { sSym.ui8Kind = MX_SK_FUNCTION; }
					else { sSym.ui8Kind = MX_SK_DATA; }
					if ( sSym.ui8Kind == MX_SK_DATA && ui8SymType == 0 && bExec ) { continue; }
					m_vSymbols.push_back( sSym );
					if ( sSec.ui32Type == MX_SHT_DYNSYM && ui8Bind != 0 ) {
						MX_EXPORT_INFO eiExport;
						eiExport.swsName = swsName;
						eiExport.ui64Address = ui64Value;
						eiExport.ui32Ordinal = uint32_t( m_vExports.size() );
						eiExport.bData = ui8SymType == 1;
						m_vExports.push_back( eiExport );
					}
				}
			}
			std::sort( vMapping.begin(), vMapping.end() );
			auto fMapMode = [&]( uint64_t _ui64A ) -> uint32_t {
				auto aIt = std::upper_bound( vMapping.begin(), vMapping.end(), std::make_pair( _ui64A, wchar_t( 0xFFFF ) ) );
				if ( aIt == vMapping.begin() ) { return 0; }
				--aIt;
				return aIt->second == L't' ? uint32_t( MX_DM_THUMB ) : uint32_t( 0 );
			};
			for ( auto & sSym : m_vSymbols ) {
				if ( sSym.ui32Mode == UINT32_MAX ) { sSym.ui32Mode = fMapMode( sSym.ui64Address ); }
			}
			std::stable_sort( m_vSymbols.begin(), m_vSymbols.end(), []( const MX_SYMBOL &_sL, const MX_SYMBOL &_sR ) {
				if ( _sL.ui64Address != _sR.ui64Address ) { return _sL.ui64Address < _sR.ui64Address; }
				return _sL.ui8Kind < _sR.ui8Kind;
			} );
			m_vSymbols.erase( std::unique( m_vSymbols.begin(), m_vSymbols.end(), []( const MX_SYMBOL &_sL, const MX_SYMBOL &_sR ) {
				return _sL.ui64Address == _sR.ui64Address && _sL.swsName == _sR.swsName;
			} ), m_vSymbols.end() );
			uint64_t ui64EntryAddr = ui64Entry;
			uint32_t ui32EntryMode = 0;
			if ( bArm && (ui64EntryAddr & 1) ) {
				ui64EntryAddr &= ~uint64_t( 1 );
				ui32EntryMode = MX_DM_THUMB;
			}
			else if ( bArm ) { ui32EntryMode = fMapMode( ui64EntryAddr ); }
			if ( fInSpace( ui64EntryAddr ) ) {
				MX_SYMBOL sEntry;
				sEntry.ui64Address = ui64EntryAddr;
				sEntry.ui8Kind = MX_SK_ENTRY;
				sEntry.ui32Mode = ui32EntryMode;
				for ( const auto & sSym : m_vSymbols ) {
					if ( sSym.ui64Address == ui64EntryAddr && sSym.ui8Kind == MX_SK_FUNCTION ) {
						sEntry.swsName = sSym.swsName;
						break;
					}
				}
				if ( sEntry.swsName.empty() ) { sEntry.swsName = _DEC_WS_9F79558F_start; }
				m_vSymbols.insert( m_vSymbols.begin(), sEntry );
			}

			for ( const auto & sSec : m_vSections ) {
				if ( (sSec.ui32Type != MX_SHT_REL && sSec.ui32Type != MX_SHT_RELA) || sSec.ui64FileOffset >= m_vFile.size() ) { continue; }
				const bool bA = sSec.ui32Type == MX_SHT_RELA;
				const uint32_t ui32EntSize = m_b64 ? (bA ? 24 : 16) : (bA ? 12 : 8);
				const uint64_t ui64Base = (bRel && sSec.ui32Info < m_vSections.size()) ? m_vSections[sSec.ui32Info].ui64Address : 0;
				const uint64_t ui64Count = std::min<uint64_t>( sSec.ui64Size, m_vFile.size() - sSec.ui64FileOffset ) / ui32EntSize;
				for ( uint64_t I = 0; I < ui64Count && m_vRelocations.size() < MX_EL_MAX_RELOCATIONS; ++I ) {
					const uint64_t ui64R = sSec.ui64FileOffset + I * ui32EntSize;
					const uint64_t ui64Off = (m_b64 ? FileValue( ui64R, 8 ) : FileValue( ui64R, 4 )) + ui64Base;
					const uint32_t ui32RelType = uint32_t( m_b64 ? (FileValue( ui64R + 8, 8 ) & 0xFFFFFFFF) : (FileValue( ui64R + 4, 4 ) & 0xFF) );
					if ( !ui32RelType || !fInSpace( ui64Off ) ) { continue; }
					const uint64_t ui64Size = (m_ui32Architecture == MX_DA_X86_64 && ui32RelType == 1) ? 8 : 4;
					m_vRelocations.push_back( (ui64Off << 8) | ui64Size );
				}
			}
			std::sort( m_vRelocations.begin(), m_vRelocations.end() );

			if ( m_ui32Architecture == MX_DA_MIPS_I || m_ui32Architecture == MX_DA_R5900 ) {
				FindIrxTables();
				for ( const auto & sSec : m_vSections ) {
					const std::wstring wsLower = CSecureWString( sSec.swsName ).c_str();
					std::wstring wsL;
					for ( wchar_t wcC : wsLower ) { wsL.push_back( (wcC >= L'A' && wcC <= L'Z') ? wchar_t( wcC - L'A' + L'a' ) : wcC ); }
					const CSecureWString swsVu = _DEC_WS_18D3493C_vu;
					const CSecureWString swsText = _DEC_WS_3B8BA7C7_text;
					if ( wsL.find( swsVu.c_str() ) == std::wstring::npos || wsL.find( swsText.c_str() ) == std::wstring::npos ) { continue; }
					if ( sSec.ui32Type == MX_SHT_NOBITS || sSec.ui64Size < 8 || sSec.ui64FileOffset >= m_vFile.size() ) { continue; }
					MX_VU_SPACE vsSpace;
					vsSpace.swsName = sSec.swsName;
					vsSpace.ui64FileOffset = sSec.ui64FileOffset;
					vsSpace.ui64Size = std::min<uint64_t>( sSec.ui64Size, m_vFile.size() - sSec.ui64FileOffset ) & ~uint64_t( 7 );
					if ( vsSpace.ui64Size && m_vVuSpaces.size() < 64 ) { m_vVuSpaces.push_back( vsSpace ); }
				}
			}
			std::stable_sort( m_vSymbols.begin() + ((m_vSymbols.size() && m_vSymbols[0].ui8Kind == MX_SK_ENTRY) ? 1 : 0), m_vSymbols.end(),
				[]( const MX_SYMBOL &_sL, const MX_SYMBOL &_sR ) { return _sL.ui64Address < _sR.ui64Address; } );
			return MX_LR_OK;
		}
		catch ( ... ) {
			m_vFile.clear();
			m_vRuns.clear();
			m_vSections.clear();
			m_vVuSpaces.clear();
			m_vSymbols.clear();
			m_vImports.clear();
			m_vExports.clear();
			m_vRelocations.clear();
			return MX_LR_OUT_OF_MEMORY;
		}
	}

	/**
	 * Determines whether bytes start an ELF file.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if the bytes start with the ELF signature.
	 **/
	bool CDisasmElfSource::IsElf( const uint8_t * _pui8Bytes, size_t _sSize ) {
		return _pui8Bytes && _sSize >= 52 && _pui8Bytes[0] == 0x7F && _pui8Bytes[1] == 'E' && _pui8Bytes[2] == 'L' && _pui8Bytes[3] == 'F';
	}

	/**
	 * Describes a space.
	 *
	 * \param _sSpace The space.
	 * \param _sSpaceInfo Receives the description.
	 * \return Returns true if the space exists.
	 **/
	bool CDisasmElfSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		if ( _sSpace >= Spaces() ) { return false; }
		try {
			if ( _sSpace == 0 ) {
				_sSpaceInfo.swsName = _DEC_WS_04FC2B5B_Image;
				_sSpaceInfo.ui64First = m_ui64First;
				_sSpaceInfo.ui64Size = m_ui64Size;
				_sSpaceInfo.ui32Architecture = m_ui32Architecture;
				_sSpaceInfo.ui32Model = m_ui32Model;
			}
			else {
				const MX_VU_SPACE & vsSpace = m_vVuSpaces[_sSpace-1];
				_sSpaceInfo.swsName = vsSpace.swsName;
				_sSpaceInfo.swsName += _DEC_WS_8AD9FCA0___VU_microcode_;
				_sSpaceInfo.ui64First = 0;
				_sSpaceInfo.ui64Size = vsSpace.ui64Size;
				_sSpaceInfo.ui32Architecture = MX_DA_PS2_VU;
			}
		}
		catch ( ... ) {}
		_sSpaceInfo.ui32Flags = MX_SF_CODE;
		_sSpaceInfo.ui32Region = uint32_t( _sSpace );
		return true;
	}

	/**
	 * Reads bytes.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes wanted.
	 * \return Returns the number of bytes read (reading stops at the first address that has none).
	 **/
	size_t CDisasmElfSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst || _sSpace >= Spaces() ) { return 0; }
		if ( _sSpace > 0 ) {
			const MX_VU_SPACE & vsSpace = m_vVuSpaces[_sSpace-1];
			if ( _ui64Address >= vsSpace.ui64Size ) { return 0; }
			const size_t sCount = size_t( std::min<uint64_t>( _sSize, vsSpace.ui64Size - _ui64Address ) );
			std::memcpy( _pui8Dst, m_vFile.data() + size_t( vsSpace.ui64FileOffset + _ui64Address ), sCount );
			return sCount;
		}
		size_t sDone = 0;
		while ( sDone < _sSize ) {
			const uint64_t ui64A = _ui64Address + sDone;
			if ( ui64A < _ui64Address ) { break; }
			auto aIt = std::upper_bound( m_vRuns.begin(), m_vRuns.end(), ui64A, []( uint64_t _ui64V, const MX_RUN &_rR ) { return _ui64V < _rR.ui64Address; } );
			if ( aIt == m_vRuns.begin() ) { break; }
			--aIt;
			const uint64_t ui64Off = ui64A - aIt->ui64Address;
			if ( ui64Off >= aIt->ui64Size ) { break; }
			const size_t sRun = size_t( std::min<uint64_t>( aIt->ui64Size - ui64Off, _sSize - sDone ) );
			for ( size_t I = 0; I < sRun; ++I ) {
				const uint64_t ui64O = ui64Off + I;
				_pui8Dst[sDone+I] = (ui64O < aIt->ui64FileSize) ? m_vFile[size_t( aIt->ui64FileOffset + ui64O )] : uint8_t( 0 );
			}
			sDone += sRun;
		}
		return sDone;
	}

	/**
	 * Gets the offset in the file of an address.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the byte comes from the file.
	 **/
	bool CDisasmElfSource::FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		if ( _sSpace >= Spaces() ) { return false; }
		if ( _sSpace > 0 ) {
			const MX_VU_SPACE & vsSpace = m_vVuSpaces[_sSpace-1];
			if ( _ui64Address >= vsSpace.ui64Size ) { return false; }
			_ui64Offset = vsSpace.ui64FileOffset + _ui64Address;
			return true;
		}
		auto aIt = std::upper_bound( m_vRuns.begin(), m_vRuns.end(), _ui64Address, []( uint64_t _ui64V, const MX_RUN &_rR ) { return _ui64V < _rR.ui64Address; } );
		if ( aIt == m_vRuns.begin() ) { return false; }
		--aIt;
		const uint64_t ui64Off = _ui64Address - aIt->ui64Address;
		if ( ui64Off >= aIt->ui64FileSize ) { return false; }
		_ui64Offset = aIt->ui64FileOffset + ui64Off;
		return true;
	}

	/**
	 * Changes bytes of the file.
	 *
	 * \param _ui64Offset The offset.
	 * \param _pui8Src The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes changed.
	 **/
	size_t CDisasmElfSource::PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || _ui64Offset >= m_vFile.size() ) { return 0; }
		const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_vFile.size() - _ui64Offset ) );
		std::memcpy( m_vFile.data() + size_t( _ui64Offset ), _pui8Src, sCount );
		return sCount;
	}

	/**
	 * Gets the address of a byte of the file.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Offset The offset in the file.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the byte is loaded in the space.
	 **/
	bool CDisasmElfSource::AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const {
		if ( _sSpace >= Spaces() ) { return false; }
		if ( _sSpace > 0 ) {
			const MX_VU_SPACE & vsSpace = m_vVuSpaces[_sSpace-1];
			if ( _ui64Offset < vsSpace.ui64FileOffset || _ui64Offset - vsSpace.ui64FileOffset >= vsSpace.ui64Size ) { return false; }
			_ui64Address = _ui64Offset - vsSpace.ui64FileOffset;
			return true;
		}
		for ( const auto & rRun : m_vRuns ) {
			if ( _ui64Offset >= rRun.ui64FileOffset && _ui64Offset - rRun.ui64FileOffset < rRun.ui64FileSize ) {
				_ui64Address = rRun.ui64Address + (_ui64Offset - rRun.ui64FileOffset);
				return true;
			}
		}
		return false;
	}

	/**
	 * Determines whether bytes are changed by relocations.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \return Returns true if a relocation touches the bytes.
	 **/
	bool CDisasmElfSource::Relocated( size_t _sSpace, uint64_t _ui64Address, size_t _sSize ) const {
		if ( _sSpace != 0 || !_sSize || m_vRelocations.empty() ) { return false; }
		auto aIt = std::lower_bound( m_vRelocations.begin(), m_vRelocations.end(), (_ui64Address + _sSize) << 8 );
		while ( aIt != m_vRelocations.begin() ) {
			--aIt;
			const uint64_t ui64Start = (*aIt) >> 8;
			const uint64_t ui64End = ui64Start + ((*aIt) & 0xFF);
			if ( ui64End > _ui64Address ) { return true; }
			if ( ui64Start + 8 <= _ui64Address ) { break; }
		}
		return false;
	}

	/**
	 * Gets the symbols of a space.
	 *
	 * \param _sSpace The space.
	 * \param _vSymbols Receives the symbols.
	 **/
	void CDisasmElfSource::Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const {
		_vSymbols.clear();
		try {
			if ( _sSpace == 0 ) { _vSymbols = m_vSymbols; }
			else if ( _sSpace < Spaces() ) {
				MX_SYMBOL sEntry;
				sEntry.ui64Address = 0;
				sEntry.ui8Kind = MX_SK_ENTRY;
				sEntry.swsName = m_vVuSpaces[_sSpace-1].swsName;
				_vSymbols.push_back( sEntry );
			}
		}
		catch ( ... ) { _vSymbols.clear(); }
	}

	/**
	 * Gets the segments (sections) of a space.
	 *
	 * \param _sSpace The space.
	 * \param _vSegments Receives the segments.
	 **/
	void CDisasmElfSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		if ( _sSpace != 0 ) {
			CDisasmSource::Segments( _sSpace, _vSegments );
			return;
		}
		try {
			for ( const auto & sSec : m_vSections ) {
				if ( !(sSec.ui64Flags & MX_SHF_ALLOC) || !sSec.ui64Size || sSec.ui64Address < m_ui64First || sSec.ui64Address - m_ui64First >= m_ui64Size ) { continue; }
				MX_SEGMENT sSeg;
				sSeg.swsName = sSec.swsName;
				sSeg.ui64First = sSec.ui64Address;
				sSeg.ui64Size = sSec.ui64Size;
				sSeg.ui32Flags = MX_GF_READ;
				if ( sSec.ui64Flags & MX_SHF_WRITE ) { sSeg.ui32Flags |= MX_GF_WRITE; }
				if ( sSec.ui64Flags & MX_SHF_EXECINSTR ) { sSeg.ui32Flags |= MX_GF_EXECUTE | MX_GF_CODE; }
				else if ( sSec.ui32Type == MX_SHT_NOBITS ) { sSeg.ui32Flags |= MX_GF_UNINITIALIZED; }
				else { sSeg.ui32Flags |= MX_GF_DATA; }
				if ( sSec.ui32Type != MX_SHT_NOBITS && sSec.ui64FileOffset < m_vFile.size() ) {
					sSeg.ui64FileOffset = sSec.ui64FileOffset;
					sSeg.ui64FileSize = std::min<uint64_t>( sSec.ui64Size, m_vFile.size() - sSec.ui64FileOffset );
					sSeg.bFile = true;
				}
				_vSegments.push_back( sSeg );
			}
			std::stable_sort( _vSegments.begin(), _vSegments.end(), []( const MX_SEGMENT &_sL, const MX_SEGMENT &_sR ) { return _sL.ui64First < _sR.ui64First; } );
			if ( _vSegments.empty() ) {
				const CSecureWString swsLoad = _DEC_WS_139309A9_LOAD;
				for ( size_t I = 0; I < m_vRuns.size(); ++I ) {
					MX_SEGMENT sSeg;
					sSeg.swsName = swsLoad;
					sSeg.swsName += std::to_wstring( I );
					sSeg.ui64First = m_vRuns[I].ui64Address;
					sSeg.ui64Size = m_vRuns[I].ui64Size;
					sSeg.ui32Flags = MX_GF_READ | MX_GF_EXECUTE | MX_GF_CODE;
					if ( m_vRuns[I].ui64FileSize ) {
						sSeg.ui64FileOffset = m_vRuns[I].ui64FileOffset;
						sSeg.ui64FileSize = m_vRuns[I].ui64FileSize;
						sSeg.bFile = true;
					}
					_vSegments.push_back( sSeg );
				}
			}
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Gets the imports (IRX import stubs).
	 *
	 * \param _sSpace The space.
	 * \param _vImports Receives the imports.
	 **/
	void CDisasmElfSource::Imports( size_t _sSpace, std::vector<MX_IMPORT_INFO> &_vImports ) const {
		_vImports.clear();
		if ( _sSpace != 0 ) { return; }
		try {
			_vImports = m_vImports;
		}
		catch ( ... ) { _vImports.clear(); }
	}

	/**
	 * Gets the exports (IRX export tables and exported symbols).
	 *
	 * \param _sSpace The space.
	 * \param _vExports Receives the exports.
	 **/
	void CDisasmElfSource::Exports( size_t _sSpace, std::vector<MX_EXPORT_INFO> &_vExports ) const {
		_vExports.clear();
		if ( _sSpace != 0 ) { return; }
		try {
			_vExports = m_vExports;
		}
		catch ( ... ) { _vExports.clear(); }
	}

	/**
	 * Reads a little-endian value from the file.
	 *
	 * \param _ui64Offset The offset.
	 * \param _ui32Bytes The size, in bytes (1 to 8).
	 * \return Returns the value, or 0 if it is outside the file.
	 **/
	uint64_t CDisasmElfSource::FileValue( uint64_t _ui64Offset, uint32_t _ui32Bytes ) const {
		if ( _ui32Bytes > 8 || _ui64Offset > m_vFile.size() || m_vFile.size() - _ui64Offset < _ui32Bytes ) { return 0; }
		uint64_t ui64Ret = 0;
		for ( uint32_t I = _ui32Bytes; I--; ) { ui64Ret = (ui64Ret << 8) | m_vFile[size_t( _ui64Offset + I )]; }
		return ui64Ret;
	}

	/**
	 * Reads a zero-terminated name from the file.
	 *
	 * \param _ui64Offset The offset.
	 * \param _sMax The most characters.
	 * \return Returns the name (non-printable characters become middle dots).
	 **/
	CSecureWString CDisasmElfSource::FileString( uint64_t _ui64Offset, size_t _sMax ) const {
		CSecureWString swsRet;
		for ( size_t I = 0; I < _sMax && _ui64Offset + I < m_vFile.size(); ++I ) {
			const uint8_t ui8C = m_vFile[size_t( _ui64Offset + I )];
			if ( !ui8C ) { break; }
			swsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0x00B7 ) );
		}
		return swsRet;
	}

	/**
	 * Reads the processor an ARM file was built for from its build attributes (.ARM.attributes, Tag_CPU_arch).
	 *
	 * \param _ui64Offset The offset of the section.
	 * \param _ui64Size The size of the section.
	 * \return Returns a CDisasmArm::MX_MODELS value (0, ARMv6K, if the attributes say nothing older).
	 **/
	uint32_t CDisasmElfSource::ArmModel( uint64_t _ui64Offset, uint64_t _ui64Size ) const {
		if ( _ui64Offset >= m_vFile.size() || _ui64Size < 6 ) { return 0; }
		const uint64_t ui64End = _ui64Offset + std::min<uint64_t>( _ui64Size, m_vFile.size() - _ui64Offset );
		if ( m_vFile[size_t( _ui64Offset )] != 'A' ) { return 0; }
		uint64_t ui64Pos = _ui64Offset + 1;
		auto fUleb = [&]( uint64_t &_ui64At, uint64_t _ui64Limit, uint64_t &_ui64Value ) {
			_ui64Value = 0;
			for ( uint32_t I = 0; I < 10 && _ui64At < _ui64Limit; ++I ) {
				const uint8_t ui8B = m_vFile[size_t( _ui64At++ )];
				_ui64Value |= uint64_t( ui8B & 0x7F ) << (7 * I);
				if ( !(ui8B & 0x80) ) { return true; }
			}
			return false;
		};
		while ( ui64Pos + 4 <= ui64End ) {
			const uint64_t ui64SubLen = FileValue( ui64Pos, 4 );
			if ( ui64SubLen < 5 || ui64SubLen > ui64End - ui64Pos ) { return 0; }
			const uint64_t ui64SubEnd = ui64Pos + ui64SubLen;
			uint64_t ui64At = ui64Pos + 4;
			const char cVendor[] = { 'a', 'e', 'a', 'b', 'i', 0 };
			bool bAeabi = ui64At + sizeof( cVendor ) <= ui64SubEnd;
			for ( size_t I = 0; I < sizeof( cVendor ) && bAeabi; ++I ) { bAeabi = m_vFile[size_t( ui64At + I )] == uint8_t( cVendor[I] ); }
			while ( ui64At < ui64SubEnd && m_vFile[size_t( ui64At )] ) { ++ui64At; }
			++ui64At;
			while ( bAeabi && ui64At + 5 <= ui64SubEnd ) {
				const uint8_t ui8Tag = m_vFile[size_t( ui64At )];
				const uint64_t ui64Len = FileValue( ui64At + 1, 4 );
				if ( ui64Len < 5 || ui64Len > ui64SubEnd - ui64At ) { return 0; }
				if ( ui8Tag == 1 ) {
					uint64_t ui64A = ui64At + 5;
					const uint64_t ui64AEnd = ui64At + ui64Len;
					while ( ui64A < ui64AEnd ) {
						uint64_t ui64AttrTag = 0, ui64V = 0;
						if ( !fUleb( ui64A, ui64AEnd, ui64AttrTag ) ) { return 0; }
						if ( ui64AttrTag == 4 || ui64AttrTag == 5 || ui64AttrTag == 67 || (ui64AttrTag > 32 && (ui64AttrTag & 1)) ) {
							while ( ui64A < ui64AEnd && m_vFile[size_t( ui64A )] ) { ++ui64A; }
							++ui64A;
							continue;
						}
						if ( !fUleb( ui64A, ui64AEnd, ui64V ) ) { return 0; }
						if ( ui64AttrTag == 6 ) {
							if ( ui64V <= 2 ) { return CDisasmArm::MX_AM_ARMV4T; }
							if ( ui64V <= 5 ) { return CDisasmArm::MX_AM_ARMV5TE; }
							return CDisasmArm::MX_AM_ARMV6K;
						}
					}
				}
				ui64At += ui64Len;
			}
			ui64Pos = ui64SubEnd;
		}
		return 0;
	}

	/**
	 * Finds the import and export tables of an IRX module.
	 **/
	void CDisasmElfSource::FindIrxTables() {
		const uint64_t ui64End = m_ui64First + m_ui64Size;
		std::vector<MX_SYMBOL> vNew;
		auto fName = [&]( uint64_t _ui64At ) {
			CSecureWString swsName;
			for ( uint32_t I = 0; I < 8; ++I ) {
				uint8_t ui8C = 0;
				if ( Read( 0, _ui64At + I, &ui8C, 1 ) != 1 || !ui8C ) { break; }
				swsName.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( L'_' ) );
			}
			return swsName;
		};
		auto fNamed = [&]( uint64_t _ui64At ) {
			for ( const auto & sSym : m_vSymbols ) {
				if ( sSym.ui64Address == _ui64At ) { return true; }
			}
			return false;
		};
		for ( uint64_t ui64A = (m_ui64First + 3) & ~uint64_t( 3 ); ui64A + 20 <= ui64End; ui64A += 4 ) {
			uint32_t ui32Magic = 0, ui32Zero = 0;
			if ( !ReadWord( ui64A, ui32Magic ) || (ui32Magic != MX_IRX_IMPORT && ui32Magic != MX_IRX_EXPORT) ) { continue; }
			if ( !ReadWord( ui64A + 4, ui32Zero ) || ui32Zero ) { continue; }
			const CSecureWString swsModule = fName( ui64A + 12 );
			if ( swsModule.empty() ) { continue; }
			if ( ui32Magic == MX_IRX_IMPORT ) {
				uint64_t ui64Stub = ui64A + 20;
				uint32_t ui32Found = 0;
				while ( ui64Stub + 8 <= ui64End && ui32Found < 1024 ) {
					uint32_t ui32Jr = 0, ui32Li = 0;
					if ( !ReadWord( ui64Stub, ui32Jr ) || !ReadWord( ui64Stub + 4, ui32Li ) ) { break; }
					if ( ui32Jr != MX_MIPS_JR_RA || (ui32Li & 0xFFFF0000) != 0x24000000 ) { break; }
					const uint32_t ui32Index = ui32Li & 0xFFFF;
					MX_IMPORT_INFO iiImport;
					iiImport.swsModule = swsModule;
					iiImport.ui64Slot = ui64Stub;
					iiImport.ui32Ordinal = ui32Index;
					iiImport.bByOrdinal = true;
					m_vImports.push_back( iiImport );
					if ( !fNamed( ui64Stub ) ) {
						MX_SYMBOL sSym;
						sSym.swsName = swsModule;
						sSym.swsName.push_back( L'_' );
						sSym.swsName += std::to_wstring( ui32Index );
						sSym.ui64Address = ui64Stub;
						sSym.ui8Kind = MX_SK_FUNCTION;
						vNew.push_back( sSym );
					}
					ui64Stub += 8;
					++ui32Found;
				}
				if ( ui32Found ) { ui64A = ui64Stub - 4; }
			}
			else {
				uint64_t ui64Ptr = ui64A + 20;
				uint32_t ui32Index = 0;
				while ( ui64Ptr + 4 <= ui64End && ui32Index < 1024 ) {
					uint32_t ui32Func = 0;
					if ( !ReadWord( ui64Ptr, ui32Func ) || !ui32Func ) { break; }
					if ( ui32Func < m_ui64First || ui32Func >= ui64End || (ui32Func & 3) ) { break; }
					MX_EXPORT_INFO eiExport;
					eiExport.swsName = swsModule;
					eiExport.swsName.push_back( L'_' );
					eiExport.swsName += std::to_wstring( ui32Index );
					eiExport.ui64Address = ui32Func;
					eiExport.ui32Ordinal = ui32Index;
					m_vExports.push_back( eiExport );
					if ( !fNamed( ui32Func ) ) {
						MX_SYMBOL sSym;
						sSym.swsName = eiExport.swsName;
						sSym.ui64Address = ui32Func;
						sSym.ui8Kind = MX_SK_FUNCTION;
						vNew.push_back( sSym );
					}
					ui64Ptr += 4;
					++ui32Index;
				}
				if ( ui32Index ) { ui64A = ui64Ptr; }
			}
		}
		m_vSymbols.insert( m_vSymbols.end(), vNew.begin(), vNew.end() );
	}

	/**
	 * Reads a 32-bit word at an address of the main space.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Value Receives the word.
	 * \return Returns true if the word could be read.
	 **/
	bool CDisasmElfSource::ReadWord( uint64_t _ui64Address, uint32_t &_ui32Value ) const {
		uint8_t ui8Bytes[4];
		if ( Read( 0, _ui64Address, ui8Bytes, 4 ) != 4 ) { return false; }
		_ui32Value = uint32_t( ui8Bytes[0] ) | (uint32_t( ui8Bytes[1] ) << 8) | (uint32_t( ui8Bytes[2] ) << 16) | (uint32_t( ui8Bytes[3] ) << 24);
		return true;
	}

}	// namespace mx
