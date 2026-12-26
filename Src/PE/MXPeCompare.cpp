#include "MXPeCompare.h"

#include "../Strings/MXStringDecoder.h"
#include "../Utilities/MXHashes.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeDebugInfo.h"
#include "MXPeFormat.h"
#include "MXPeResources.h"
#include "MXPeRichHeader.h"

#include <algorithm>
#include <cstring>
#include <map>

namespace mx {

	namespace {

		typedef CPeCompare												P;

		const size_t													g_sMaxItems = 50000;

		std::wstring													VersionText( uint32_t _ui32Ms, uint32_t _ui32Ls ) {
			return std::to_wstring( _ui32Ms >> 16 ) + std::wstring( 1, L'.' ) + std::to_wstring( _ui32Ms & 0xFFFF ) + std::wstring( 1, L'.' ) + std::to_wstring( _ui32Ls >> 16 ) +
				std::wstring( 1, L'.' ) + std::to_wstring( _ui32Ls & 0xFFFF );
		}

	}	// namespace

	// == Functions.
	/**
	 * Compares two PE files.  Both files are read through their objects; neither is executed.
	 *
	 * \param _poA This file.
	 * \param _poB The other file.
	 * \param _abCancel Set to stop.
	 * \param _aui32Progress Receives the progress (0 to 1,000).
	 * \param _rResult Receives the result.
	 * \return Returns true if the comparison finished.
	 **/
	bool CPeCompare::Compare( const CPeObject &_poA, const CPeObject &_poB, const std::atomic<bool> &_abCancel, std::atomic<uint32_t> &_aui32Progress, MX_RESULT &_rResult ) {
		_rResult = MX_RESULT();
		_rResult.wsPathA = _poA.GetPath();
		_rResult.wsPathB = _poB.GetPath();
		_rResult.ui64SizeA = _poA.FileSize();
		_rResult.ui64SizeB = _poB.FileSize();
		_aui32Progress = 0;
		try {
			AddPair( _rResult, MX_C_FILE, _DEC_WS_874FB9B9_File_size, Dec( _poA.FileSize() ) + _DEC_WS_C1D51046__bytes, Dec( _poB.FileSize() ) + _DEC_WS_C1D51046__bytes );
			{
				const std::vector<MX_FIELD> vA = Fields( _poA ), vB = Fields( _poB );
				for ( const auto & aF : vA ) {
					const auto aIt = std::find_if( vB.begin(), vB.end(), [&]( const MX_FIELD &_fF ) { return _fF.wsName == aF.wsName; } );
					MX_ITEM & iItem = aIt == vB.end() ? AddPair( _rResult, MX_C_HEADERS, aF.wsName, Hex( aF.ui64Value, aF.ui32Size * 2 ), std::wstring() ) :
						AddPair( _rResult, MX_C_HEADERS, aF.wsName, Hex( aF.ui64Value, std::max( aF.ui32Size, aIt->ui32Size ) * 2 ), Hex( aIt->ui64Value, std::max( aF.ui32Size, aIt->ui32Size ) * 2 ), aF.bExpected );
					if ( aIt == vB.end() ) { iItem.ui8Status = MX_S_REMOVED; }
					iItem.bOffsetA = true;
					iItem.ui64OffsetA = aF.ui64Offset;
					iItem.ui64LengthA = aF.ui32Size;
					if ( aIt != vB.end() ) {
						iItem.bOffsetB = true;
						iItem.ui64OffsetB = aIt->ui64Offset;
						iItem.ui64LengthB = aIt->ui32Size;
					}
					if ( aF.bExpected ) { iItem.wsNote = _DEC_WS_BEB82C14_This_value_changes_with_every_build__so_a_difference_here_does_not_mean_the_code_changed_; }
				}
				for ( const auto & aF : vB ) {
					if ( std::find_if( vA.begin(), vA.end(), [&]( const MX_FIELD &_fF ) { return _fF.wsName == aF.wsName; } ) != vA.end() ) { continue; }
					MX_ITEM & iItem = AddPair( _rResult, MX_C_HEADERS, aF.wsName, std::wstring(), Hex( aF.ui64Value, aF.ui32Size * 2 ) );
					iItem.ui8Status = MX_S_ADDED;
					iItem.bOffsetB = true;
					iItem.ui64OffsetB = aF.ui64Offset;
					iItem.ui64LengthB = aF.ui32Size;
				}
			}
			_aui32Progress = 30;
			{
				const auto & vDA = _poA.DataDirectory();
				const auto & vDB = _poB.DataDirectory();
				for ( size_t I = 0; I < 16 && (I < vDA.size() || I < vDB.size()); ++I ) {
					const std::wstring wsName = std::wstring( CPeFormat::DirectoryName( uint32_t( I ) ) );
					const bool bA = I < vDA.size() && (vDA[I].VirtualAddress || vDA[I].Size);
					const bool bB = I < vDB.size() && (vDB[I].VirtualAddress || vDB[I].Size);
					if ( !bA && !bB ) { continue; }
					auto fText = [&]( const MX_DATA_DIRECTORY &_iddD ) { return Hex( _iddD.VirtualAddress, 8 ) + _DEC_WS_43865999___ + Dec( _iddD.Size ) + _DEC_WS_C1D51046__bytes; };
					MX_ITEM & iItem = AddPair( _rResult, MX_C_DIRECTORIES, wsName, bA ? fText( vDA[I] ) : std::wstring(), bB ? fText( vDB[I] ) : std::wstring() );
					if ( !bA ) { iItem.ui8Status = MX_S_ADDED; }
					else if ( !bB ) { iItem.ui8Status = MX_S_REMOVED; }
					if ( I < vDA.size() ) {
						iItem.bOffsetA = true;
						iItem.ui64OffsetA = uint64_t( _poA.DataDirsOffset() ) + I * 8;
						iItem.ui64LengthA = 8;
					}
					if ( I < vDB.size() ) {
						iItem.bOffsetB = true;
						iItem.ui64OffsetB = uint64_t( _poB.DataDirsOffset() ) + I * 8;
						iItem.ui64LengthB = 8;
					}
					if ( iItem.ui8Status == MX_S_CHANGED && bA && bB && vDA[I].Size == vDB[I].Size ) { iItem.wsNote = _DEC_WS_FA3864A2_Same_size_at_a_different_address__the_layout_moved_; }
				}
			}
			{
				const auto & vSA = _poA.Sections();
				const auto & vSB = _poB.Sections();
				std::vector<bool> vUsedB( vSB.size(), false );
				auto fName = [&]( const CPeObject &_poPe, size_t _sIdx ) { return Wide( _poPe.SectionName( _sIdx ) ); };
				for ( size_t I = 0; I < vSA.size(); ++I ) {
					MX_SECTION sSect;
					sSect.wsName = fName( _poA, I );
					sSect.sA = I;
					for ( size_t J = 0; J < vSB.size(); ++J ) {
						if ( !vUsedB[J] && fName( _poB, J ) == sSect.wsName ) {
							sSect.sB = J;
							vUsedB[J] = true;
							break;
						}
					}
					_rResult.vSections.push_back( sSect );
				}
				for ( size_t J = 0; J < vSB.size(); ++J ) {
					if ( vUsedB[J] ) { continue; }
					MX_SECTION sSect;
					sSect.wsName = fName( _poB, J );
					sSect.sB = J;
					_rResult.vSections.push_back( sSect );
				}
				const size_t sTotal = std::max<size_t>( _rResult.vSections.size(), 1 );
				for ( size_t S = 0; S < _rResult.vSections.size(); ++S ) {
					if ( _abCancel ) {
						_rResult.bCancelled = true;
						return false;
					}
					MX_SECTION & sSect = _rResult.vSections[S];
					const std::wstring wsLabel = sSect.wsName.size() ? sSect.wsName : std::wstring( _DEC_WS_B2C6BC54__unnamed_ );
					if ( sSect.sA != SIZE_MAX ) {
						sSect.ui64OffsetA = vSA[sSect.sA].PointerToRawData;
						sSect.ui32VirtA = vSA[sSect.sA].Misc.VirtualSize;
						sSect.ui32CharsA = vSA[sSect.sA].Characteristics;
					}
					if ( sSect.sB != SIZE_MAX ) {
						sSect.ui64OffsetB = vSB[sSect.sB].PointerToRawData;
						sSect.ui32VirtB = vSB[sSect.sB].Misc.VirtualSize;
						sSect.ui32CharsB = vSB[sSect.sB].Characteristics;
					}
					if ( sSect.sA == SIZE_MAX || sSect.sB == SIZE_MAX ) {
						sSect.ui8Status = sSect.sA == SIZE_MAX ? MX_S_ADDED : MX_S_REMOVED;
						sSect.dSimilarity = 0.0;
						MX_ITEM & iItem = AddPair( _rResult, MX_C_SECTIONS, wsLabel, sSect.sA != SIZE_MAX ? Dec( vSA[sSect.sA].SizeOfRawData ) + _DEC_WS_371B7F90__raw_bytes : std::wstring(),
							sSect.sB != SIZE_MAX ? Dec( vSB[sSect.sB].SizeOfRawData ) + _DEC_WS_371B7F90__raw_bytes : std::wstring() );
						iItem.ui8Status = sSect.ui8Status;
						if ( sSect.sA != SIZE_MAX ) {
							iItem.bOffsetA = true;
							iItem.ui64OffsetA = uint64_t( _poA.SectionsOffset() ) + sSect.sA * 40;
							iItem.ui64LengthA = 40;
						}
						if ( sSect.sB != SIZE_MAX ) {
							iItem.bOffsetB = true;
							iItem.ui64OffsetB = uint64_t( _poB.SectionsOffset() ) + sSect.sB * 40;
							iItem.ui64LengthB = 40;
						}
						continue;
					}
					const auto & aA = vSA[sSect.sA];
					const auto & aB = vSB[sSect.sB];
					const std::wstring wsArrow = std::wstring( 1, L' ' ) + std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' );
					const uint32_t ui32FA[5] = { aA.Misc.VirtualSize, aA.VirtualAddress, aA.SizeOfRawData, aA.PointerToRawData, aA.Characteristics };
					const uint32_t ui32FB[5] = { aB.Misc.VirtualSize, aB.VirtualAddress, aB.SizeOfRawData, aB.PointerToRawData, aB.Characteristics };
					const uint32_t ui32FOff[5] = { 8, 12, 16, 20, 36 };
					const std::wstring wsFieldNames[5] = { _DEC_WS_77BD107F_VirtualSize, _DEC_WS_823DF0EC_VirtualAddress, _DEC_WS_22B670F2_SizeOfRawData, _DEC_WS_26594F0E_PointerToRawData, _DEC_WS_F8F28FC8_Characteristics };
					for ( size_t F = 0; F < 5; ++F ) {
						MX_ITEM & iItem = AddPair( _rResult, MX_C_SECTIONS, wsLabel + wsArrow + wsFieldNames[F], Hex( ui32FA[F], 8 ), Hex( ui32FB[F], 8 ) );
						iItem.bOffsetA = iItem.bOffsetB = true;
						iItem.ui64OffsetA = uint64_t( _poA.SectionsOffset() ) + sSect.sA * 40 + ui32FOff[F];
						iItem.ui64OffsetB = uint64_t( _poB.SectionsOffset() ) + sSect.sB * 40 + ui32FOff[F];
						iItem.ui64LengthA = iItem.ui64LengthB = 4;
					}
					CompareSectionData( _poA, _poB, sSect, _abCancel );
					sSect.ui8Status = (sSect.bHashEqual && aA.Misc.VirtualSize == aB.Misc.VirtualSize && aA.Characteristics == aB.Characteristics) ? MX_S_SAME : MX_S_CHANGED;
					std::wstring wsSim = sSect.bHashEqual ? std::wstring( _DEC_WS_13E6FEB1_Identical ) : (Dec( sSect.ui64DiffBytes ) + _DEC_WS_4D0605EC__bytes_differ__ +
						std::to_wstring( uint32_t( sSect.dSimilarity * 1000.0 ) / 10 ) + std::wstring( 1, L'.' ) + std::to_wstring( uint32_t( sSect.dSimilarity * 1000.0 ) % 10 ) + _DEC_WS_81CE56F7___similar);
					MX_ITEM & iData = AddPair( _rResult, MX_C_SECTIONS, wsLabel + wsArrow + _DEC_WS_04B15281_Raw_data, Dec( sSect.ui64RawA ) + _DEC_WS_C1D51046__bytes, Dec( sSect.ui64RawB ) + _DEC_WS_C1D51046__bytes );
					iData.ui8Status = sSect.bHashEqual ? MX_S_SAME : MX_S_CHANGED;
					iData.wsNote = wsSim;
					iData.bOffsetA = sSect.ui64RawA != 0;
					iData.bOffsetB = sSect.ui64RawB != 0;
					iData.ui64OffsetA = sSect.ui64OffsetA + (sSect.bFirstDiff ? sSect.ui64FirstDiff : 0);
					iData.ui64OffsetB = sSect.ui64OffsetB + (sSect.bFirstDiff ? sSect.ui64FirstDiff : 0);
					iData.ui64LengthA = iData.ui64LengthB = 1;
					_aui32Progress = uint32_t( 40 + (S + 1) * 260 / sTotal );
				}
			}
			_aui32Progress = 300;
			{
				auto fImports = [&]( const CPeObject &_poPe, std::vector<MX_KEYED> &_vMods, std::vector<MX_KEYED> &_vFuncs ) {
					const auto & vMods = _poPe.ImportModules();
					for ( const auto & aM : vMods ) {
						MX_KEYED kMod;
						kMod.wsKey = Lower( Wide( aM.sName ) ) + (aM.bDelay ? _DEC_WS_249131BB___delay_load_ : std::wstring());
						kMod.wsValue = Wide( aM.sName ) + (aM.bDelay ? _DEC_WS_249131BB___delay_load_ : std::wstring());
						_vMods.push_back( kMod );
					}
					for ( const auto & aF : _poPe.ImportFunctions() ) {
						if ( aF.sModule >= vMods.size() ) { continue; }
						MX_KEYED kFunc;
						const std::wstring wsFn = aF.bByOrdinal ? _DEC_WS_70659EFF__ + std::to_wstring( aF.ui16Ordinal ) : Wide( aF.sName );
						kFunc.wsKey = Lower( Wide( vMods[aF.sModule].sName ) ) + std::wstring( 1, L'!' ) + wsFn;
						kFunc.wsValue = Wide( vMods[aF.sModule].sName ) + std::wstring( 1, L'!' ) + wsFn;
						_vFuncs.push_back( kFunc );
					}
				};
				std::vector<MX_KEYED> vModA, vFnA, vModB, vFnB;
				fImports( _poA, vModA, vFnA );
				fImports( _poB, vModB, vFnB );
				AddPair( _rResult, MX_C_IMPORTS, _DEC_WS_D80C535B_Imported_DLLs, Dec( vModA.size() ), Dec( vModB.size() ) );
				AddPair( _rResult, MX_C_IMPORTS, _DEC_WS_4656C391_Imported_functions, Dec( vFnA.size() ), Dec( vFnB.size() ) );
				CompareKeyed( _rResult, MX_C_IMPORTS, vModA, vModB, false, _DEC_WS_2B104413_DLL_ );
				CompareKeyed( _rResult, MX_C_IMPORTS, vFnA, vFnB, false, std::wstring() );
			}
			_aui32Progress = 320;
			{
				auto fExports = [&]( const CPeObject &_poPe, std::vector<MX_KEYED> &_vOut ) {
					const MX_IMAGE_EXPORT_DIRECTORY * piedDir = _poPe.HasExportDesc() ? _poPe.ExportDescriptor() : nullptr;
					if ( !piedDir ) { return; }
					const auto & vNames = _poPe.ExportNames();
					for ( const auto & aE : _poPe.ExportEntries() ) {
						if ( !aE.bRead || !aE.ui32Rva ) { continue; }
						std::wstring wsName;
						for ( uint32_t ui32N : aE.vNames ) {
							if ( ui32N < vNames.size() && vNames[ui32N].bNameRead ) {
								wsName = Wide( vNames[ui32N].sName );
								break;
							}
						}
						MX_KEYED kExp;
						kExp.wsKey = wsName.size() ? wsName : _DEC_WS_70659EFF__ + std::to_wstring( uint64_t( piedDir->Base ) + aE.ui32Index );
						kExp.wsValue = aE.bForwarder ? std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' ) + Wide( aE.sForwarder ) : _DEC_WS_FA7D14BB_RVA_ + Hex( aE.ui32Rva, 8 );
						_vOut.push_back( kExp );
					}
				};
				std::vector<MX_KEYED> vA, vB;
				fExports( _poA, vA );
				fExports( _poB, vB );
				if ( vA.size() || vB.size() ) {
					AddPair( _rResult, MX_C_EXPORTS, _DEC_WS_EF7F2DBA_Export_module_name, _poA.ExportModuleName().size() ? Wide( _poA.ExportModuleName() ) : std::wstring( _DEC_WS_DC2DBF53__empty_ ),
						_poB.ExportModuleName().size() ? Wide( _poB.ExportModuleName() ) : std::wstring( _DEC_WS_DC2DBF53__empty_ ) );
					AddPair( _rResult, MX_C_EXPORTS, _DEC_WS_B950CF6A_Exported_functions, Dec( vA.size() ), Dec( vB.size() ) );
					CompareKeyed( _rResult, MX_C_EXPORTS, vA, vB, false, std::wstring() );
				}
			}
			_aui32Progress = 340;
			{
				auto fResources = [&]( const CPeObject &_poPe, std::vector<MX_KEYED> &_vOut ) {
					CPeResources prRes;
					if ( !prRes.Load( _poPe ) ) { return; }
					for ( const auto & aE : prRes.Entries() ) {
						if ( !aE.bInFile ) { continue; }
						MX_KEYED kRes;
						kRes.wsKey = CPeResources::TypeDisplayName( aE.idType ) + _DEC_WS_EE7E8757____ + (aE.idName.bName ? aE.idName.wsName : std::to_wstring( aE.idName.ui16Id )) + _DEC_WS_EE7E8757____ + std::to_wstring( aE.ui16Lang );
						uint8_t ui8Sha[32] = {};
						if ( aE.bReadable ) {
							CHashes::MX_SHA256 sSha;
							sSha.Reset();
							const auto & vData = aE.Data();
							if ( vData.size() ) { sSha.Update( vData.data(), vData.size() ); }
							sSha.Final( ui8Sha );
						}
						kRes.wsValue = Dec( aE.ui32OriginalSize ) + _DEC_WS_C1D51046__bytes + (aE.bReadable ? _DEC_WS_AFF25220___SHA_256_ + HashText( ui8Sha, 6 ) + std::wstring( 1, wchar_t( 0x2026 ) ) : std::wstring());
						kRes.ui64Offset = aE.bFileOffset ? aE.ui64FileOffset : 0;
						kRes.ui64Length = aE.ui32OriginalSize;
						_vOut.push_back( kRes );
					}
				};
				std::vector<MX_KEYED> vA, vB;
				fResources( _poA, vA );
				fResources( _poB, vB );
				if ( vA.size() || vB.size() ) {
					AddPair( _rResult, MX_C_RESOURCES, _DEC_WS_6D97690D_Resources, Dec( vA.size() ), Dec( vB.size() ) );
					CompareKeyed( _rResult, MX_C_RESOURCES, vA, vB, true, std::wstring() );
				}
			}
			_aui32Progress = 370;
			{
				CPeObject::MX_VERSION_INFO viA, viB;
				const bool bA = _poA.GetVersionInfo( viA ) && viA.bHasFixed;
				const bool bB = _poB.GetVersionInfo( viB ) && viB.bHasFixed;
				if ( bA || bB ) {
					AddPair( _rResult, MX_C_VERSION, _DEC_WS_893B323C_File_version, bA ? VersionText( viA.ui32FileVersionMs, viA.ui32FileVersionLs ) : std::wstring(), bB ? VersionText( viB.ui32FileVersionMs, viB.ui32FileVersionLs ) : std::wstring() );
					AddPair( _rResult, MX_C_VERSION, _DEC_WS_937075D1_Product_version, bA ? VersionText( viA.ui32ProductVersionMs, viA.ui32ProductVersionLs ) : std::wstring(), bB ? VersionText( viB.ui32ProductVersionMs, viB.ui32ProductVersionLs ) : std::wstring() );
					AddPair( _rResult, MX_C_VERSION, _DEC_WS_14AF4D49_File_flags, bA ? Hex( viA.ui32FileFlags, 8 ) : std::wstring(), bB ? Hex( viB.ui32FileFlags, 8 ) : std::wstring() );
					std::vector<MX_KEYED> vA, vB;
					for ( const auto & aS : viA.vStrings ) { vA.push_back( { aS.wsKey, aS.wsValue, 0, 0 } ); }
					for ( const auto & aS : viB.vStrings ) { vB.push_back( { aS.wsKey, aS.wsValue, 0, 0 } ); }
					CompareKeyed( _rResult, MX_C_VERSION, vA, vB, true, std::wstring() );
				}
			}
			{
				CPeDebugInfo diA, diB;
				diA.Load( _poA );
				diB.Load( _poB );
				if ( diA.Entries().size() || diB.Entries().size() ) {
					std::vector<MX_KEYED> vA, vB;
					auto fTypes = [&]( const CPeDebugInfo &_diD, std::vector<MX_KEYED> &_vOut ) {
						std::map<uint32_t, uint32_t> mCount;
						for ( const auto & aE : _diD.Entries() ) {
							const uint32_t ui32N = ++mCount[aE.iddDir.Type];
							_vOut.push_back( { CPeDebugInfo::TypeName( aE.iddDir.Type ) + (ui32N > 1 ? _DEC_WS_763A472F___ + std::to_wstring( ui32N ) : std::wstring()), Dec( aE.iddDir.SizeOfData ) + _DEC_WS_C1D51046__bytes,
								aE.bRecordFile ? aE.ui64RecordOffset : 0, 28 } );
						}
					};
					fTypes( diA, vA );
					fTypes( diB, vB );
					CompareKeyed( _rResult, MX_C_DEBUG, vA, vB, true, _DEC_WS_1B068C34_Debug_entry_ );
					const CPeDebugInfo::MX_ENTRY * peA = diA.CodeViewEntry();
					const CPeDebugInfo::MX_ENTRY * peB = diB.CodeViewEntry();
					if ( peA || peB ) {
						AddPair( _rResult, MX_C_DEBUG, _DEC_WS_2901ADB5_PDB_path, peA ? Wide( peA->cvCodeView.sPath ) : std::wstring(), peB ? Wide( peB->cvCodeView.sPath ) : std::wstring() );
						MX_ITEM & iKey = AddPair( _rResult, MX_C_DEBUG, _DEC_WS_B7FF5DFE_PDB_identity__GUID_and_age_, peA ? CPeDebugInfo::SymbolStoreKey( peA->cvCodeView ) : std::wstring(),
							peB ? CPeDebugInfo::SymbolStoreKey( peB->cvCodeView ) : std::wstring(), true );
						iKey.wsNote = _DEC_WS_C872EAC6_The_PDB_GUID_changes_with_every_link__so_the_two_files_need_different_symbol_files_even_when_the_code_is_the_same_;
					}
				}
			}
			_aui32Progress = 390;
			{
				CPeRichHeader rhA, rhB;
				const bool bA = rhA.Load( _poA ) && rhA.Present();
				const bool bB = rhB.Load( _poB ) && rhB.Present();
				if ( bA || bB ) {
					AddPair( _rResult, MX_C_RICH, _DEC_WS_104ACC22_Rich_header, bA ? Dec( rhA.Entries().size() ) + _DEC_WS_9DA53A07__records : std::wstring(), bB ? Dec( rhB.Entries().size() ) + _DEC_WS_9DA53A07__records : std::wstring() );
					std::vector<MX_KEYED> vA, vB;
					auto fRich = [&]( const CPeRichHeader &_rhR, std::vector<MX_KEYED> &_vOut ) {
						for ( const auto & aE : _rhR.Entries() ) {
							bool bExact = false;
							const std::wstring wsTool = CPeRichHeader::ToolName( aE.ProdId() );
							const std::wstring wsSet = CPeRichHeader::ToolsetName( aE.ProdId(), aE.Build(), bExact );
							_vOut.push_back( { wsTool + _DEC_WS_1BC323AA__build_ + std::to_wstring( aE.Build() ) + (wsSet.size() ? _DEC_WS_E1E89EA7___ + wsSet + _DEC_WS_90B077E1__ : std::wstring()), Dec( aE.ui32Count ) + _DEC_WS_B322AEB2__objects, aE.ui64Offset, 8 } );
						}
					};
					fRich( rhA, vA );
					fRich( rhB, vB );
					CompareKeyed( _rResult, MX_C_RICH, vA, vB, true, std::wstring() );
				}
			}
			{
				const auto & vDA = _poA.DataDirectory();
				const auto & vDB = _poB.DataDirectory();
				const bool bA = vDA.size() > 4 && vDA[4].VirtualAddress && vDA[4].Size;
				const bool bB = vDB.size() > 4 && vDB[4].VirtualAddress && vDB[4].Size;
				if ( bA || bB ) {
					MX_ITEM & iItem = AddPair( _rResult, MX_C_SIGNATURES, _DEC_WS_0B59D20D_Certificate_table, bA ? Dec( _poA.Certificates().size() ) + _DEC_WS_DA67FA0E__certificates__ + Dec( vDA[4].Size ) + _DEC_WS_C1D51046__bytes : std::wstring( _DEC_WS_A8FDCE86_Not_signed ),
						bB ? Dec( _poB.Certificates().size() ) + _DEC_WS_DA67FA0E__certificates__ + Dec( vDB[4].Size ) + _DEC_WS_C1D51046__bytes : std::wstring( _DEC_WS_A8FDCE86_Not_signed ) );
					if ( bA != bB ) { iItem.ui8Status = bA ? MX_S_REMOVED : MX_S_ADDED; }
					iItem.bOffsetA = bA;
					iItem.ui64OffsetA = bA ? vDA[4].VirtualAddress : 0;
					iItem.ui64LengthA = bA ? vDA[4].Size : 0;
					iItem.bOffsetB = bB;
					iItem.ui64OffsetB = bB ? vDB[4].VirtualAddress : 0;
					iItem.ui64LengthB = bB ? vDB[4].Size : 0;
					if ( bA && bB && iItem.ui8Status == MX_S_SAME ) {
						std::vector<uint8_t> vBA( std::min<uint32_t>( vDA[4].Size, 16 * 1024 * 1024 ) ), vBB( std::min<uint32_t>( vDB[4].Size, 16 * 1024 * 1024 ) );
						const bool bRead = _poA.ReadFileBytes( vDA[4].VirtualAddress, vBA.data(), uint32_t( vBA.size() ) ) && _poB.ReadFileBytes( vDB[4].VirtualAddress, vBB.data(), uint32_t( vBB.size() ) );
						if ( bRead && vBA != vBB ) {
							iItem.ui8Status = MX_S_CHANGED;
							iItem.wsNote = _DEC_WS_E543027D_The_certificate_tables_have_the_same_size_but_different_contents__a_different_signature_or_timestamp__;
						}
					}
				}
			}
			{
				const bool bA = _poA.OverlaySize() != 0, bB = _poB.OverlaySize() != 0;
				if ( bA || bB ) {
					MX_ITEM & iItem = AddPair( _rResult, MX_C_OVERLAY, _DEC_WS_76420522_Overlay, bA ? Dec( _poA.OverlaySize() ) + _DEC_WS_0A2B2AE2__bytes_at_ + Hex( _poA.OverlayOffset(), 8 ) : std::wstring(),
						bB ? Dec( _poB.OverlaySize() ) + _DEC_WS_0A2B2AE2__bytes_at_ + Hex( _poB.OverlayOffset(), 8 ) : std::wstring() );
					if ( bA != bB ) { iItem.ui8Status = bA ? MX_S_REMOVED : MX_S_ADDED; }
					iItem.bOffsetA = bA;
					iItem.ui64OffsetA = _poA.OverlayOffset();
					iItem.ui64LengthA = _poA.OverlaySize();
					iItem.bOffsetB = bB;
					iItem.ui64OffsetB = _poB.OverlayOffset();
					iItem.ui64LengthB = _poB.OverlaySize();
				}
			}
			_aui32Progress = 400;
			if ( !CompareBytes( _poA, _poB, _rResult, _abCancel, _aui32Progress, 400, 1000 ) ) {
				_rResult.bCancelled = _abCancel.load();
				for ( const auto & aI : _rResult.vItems ) { ++_rResult.sCounts[aI.ui8Status]; }
				return false;
			}
			{
				MX_ITEM & iHash = AddPair( _rResult, MX_C_FILE, _DEC_WS_11F5C49E_SHA_256, HashText( _rResult.ui8ShaA, 32 ), HashText( _rResult.ui8ShaB, 32 ) );
				iHash.wsNote = _rResult.bIdentical ? _DEC_WS_AD18C353_The_files_are_byte_for_byte_identical_ : std::wstring();
				const std::wstring wsBytes = Dec( _rResult.ui64DiffBytes ) + _DEC_WS_B4158181__bytes_in_ + Dec( _rResult.vRanges.size() ) + (_rResult.bRangesCapped ? _DEC_WS_BC16DF51___runs : _DEC_WS_A69D7C1A__runs);
				MX_ITEM & iBytes = AddPair( _rResult, MX_C_FILE, _DEC_WS_96B0E5B8_Differing_bytes_at_the_same_offsets, wsBytes, wsBytes );
				iBytes.wsNote = Dec( _rResult.ui64Common ) + _DEC_WS_EC1C85DD__bytes_compared__the_length_of_the_shorter_file__;
				iBytes.ui8Status = _rResult.ui64DiffBytes || _rResult.ui64SizeA != _rResult.ui64SizeB ? MX_S_CHANGED : MX_S_SAME;
			}
		}
		catch ( ... ) {
			for ( const auto & aI : _rResult.vItems ) { ++_rResult.sCounts[aI.ui8Status]; }
			return false;
		}
		for ( const auto & aI : _rResult.vItems ) { ++_rResult.sCounts[aI.ui8Status]; }
		_rResult.bComplete = true;
		_aui32Progress = 1000;
		return true;
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui8Status The status (MX_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeCompare::StatusName( uint8_t _ui8Status ) {
		switch ( _ui8Status ) {
			case MX_S_CHANGED : { return _DEC_WS_6C4E0466_Changed; }
			case MX_S_ADDED : { return _DEC_WS_8A72DE27_Only_in_other; }
			case MX_S_REMOVED : { return _DEC_WS_6796B5D5_Only_in_this; }
			default : { return _DEC_WS_5C625E7A_Same; }
		}
	}

	/**
	 * Gets the name of a category.
	 *
	 * \param _ui8Category The category (MX_CATEGORY).
	 * \return Returns the name.
	 **/
	std::wstring CPeCompare::CategoryName( uint8_t _ui8Category ) {
		switch ( _ui8Category ) {
			case MX_C_FILE : { return _DEC_WS_2CAD992E_File; }
			case MX_C_HEADERS : { return _DEC_WS_38BE7619_Headers; }
			case MX_C_DIRECTORIES : { return _DEC_WS_BEA255EA_Data_Directories; }
			case MX_C_SECTIONS : { return _DEC_WS_D2E021CE_Sections; }
			case MX_C_IMPORTS : { return _DEC_WS_B728D480_Imports; }
			case MX_C_EXPORTS : { return _DEC_WS_23932DDC_Exports; }
			case MX_C_RESOURCES : { return _DEC_WS_6D97690D_Resources; }
			case MX_C_VERSION : { return _DEC_WS_70A1EA5F_Version; }
			case MX_C_DEBUG : { return _DEC_WS_AD6468A3_Debug; }
			case MX_C_RICH : { return _DEC_WS_17E6C914_Rich_Header; }
			case MX_C_SIGNATURES : { return _DEC_WS_552635DC_Signatures; }
			default : { return _DEC_WS_76420522_Overlay; }
		}
	}

	/**
	 * Formats a SHA-256 digest.
	 *
	 * \param _pui8Digest The digest.
	 * \param _sBytes The number of bytes to show.
	 * \return Returns lowercase hexadecimal digits.
	 **/
	std::wstring CPeCompare::HashText( const uint8_t * _pui8Digest, size_t _sBytes ) {
		std::wstring wsRet;
		for ( size_t I = 0; I < _sBytes && I < 32; ++I ) {
			const uint8_t ui8Hi = uint8_t( _pui8Digest[I] >> 4 ), ui8Lo = uint8_t( _pui8Digest[I] & 0xF );
			wsRet.push_back( wchar_t( ui8Hi < 10 ? L'0' + ui8Hi : L'a' + (ui8Hi - 10) ) );
			wsRet.push_back( wchar_t( ui8Lo < 10 ? L'0' + ui8Lo : L'a' + (ui8Lo - 10) ) );
		}
		return wsRet;
	}

	/**
	 * Formats a value as hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns 0x followed by the digits.
	 **/
	std::wstring CPeCompare::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		std::wstring wsRet;
		do {
			const uint8_t ui8N = uint8_t( _ui64Value & 0xF );
			wsRet.insert( wsRet.begin(), wchar_t( ui8N < 10 ? L'0' + ui8N : L'A' + (ui8N - 10) ) );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		while ( wsRet.size() < _ui32Digits ) { wsRet.insert( wsRet.begin(), L'0' ); }
		return _DEC_WS_C041DD02_0x + wsRet;
	}

	/**
	 * Formats a number with digit grouping.
	 *
	 * \param _ui64Value The value.
	 * \return Returns the digits.
	 **/
	std::wstring CPeCompare::Dec( uint64_t _ui64Value ) {
		return std::wstring( CPeFormat::Dec( _ui64Value ) );
	}

	/**
	 * Gets the header fields of a file.
	 *
	 * \param _poPe The file.
	 * \return Returns the fields.
	 **/
	std::vector<CPeCompare::MX_FIELD> CPeCompare::Fields( const CPeObject &_poPe ) {
		std::vector<MX_FIELD> vRet;
		const std::wstring wsArrow = std::wstring( 1, L' ' ) + std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' );
		auto fAdd = [&]( const std::wstring &_wsName, uint64_t _ui64Value, uint64_t _ui64Offset, uint32_t _ui32Size, bool _bExpected ) {
			MX_FIELD fField;
			fField.wsName = _wsName;
			fField.ui64Value = _ui64Value;
			fField.ui64Offset = _ui64Offset;
			fField.ui32Size = _ui32Size;
			fField.bExpected = _bExpected;
			vRet.push_back( fField );
		};
		const uint64_t ui64Coff = _poPe.CoffHeaderOffset();
		fAdd( _DEC_WS_C1831AE5_IMAGE_DOS_HEADER + wsArrow + _DEC_WS_56C8A815_e_lfanew, ui64Coff, 0x3C, 4, false );
		const std::wstring wsCoff = _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + wsArrow;
		const MX_COFF_HEADER & chH = _poPe.CoffHeader();
		fAdd( wsCoff + _DEC_WS_DAB8E618_Machine, chH.Machine, ui64Coff + 4, 2, false );
		fAdd( wsCoff + _DEC_WS_63A115CA_NumberOfSections, chH.NumberOfSections, ui64Coff + 6, 2, false );
		fAdd( wsCoff + _DEC_WS_52BE8619_TimeDateStamp, chH.TimeDateStamp, ui64Coff + 8, 4, true );
		fAdd( wsCoff + _DEC_WS_1A0B4ED9_PointerToSymbolTable, chH.PointerToSymbolTable, ui64Coff + 12, 4, false );
		fAdd( wsCoff + _DEC_WS_5AE35422_NumberOfSymbols, chH.NumberOfSymbols, ui64Coff + 16, 4, false );
		fAdd( wsCoff + _DEC_WS_C171929F_SizeOfOptionalHeader, chH.SizeOfOptionalHeader, ui64Coff + 20, 2, false );
		fAdd( wsCoff + _DEC_WS_F8F28FC8_Characteristics, chH.Characteristics, ui64Coff + 22, 2, false );
		const uint64_t ui64Opt = _poPe.WinHeaderOffset();
		const std::wstring wsOpt = _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + wsArrow;
		const MX_COFF_WINDOW_OPT & woW = _poPe.WinHeader();
		fAdd( wsOpt + _DEC_WS_C8C7C62A_Magic, woW.Magic, ui64Opt, 2, false );
		fAdd( wsOpt + _DEC_WS_A61E71E1_MajorLinkerVersion, woW.MajorLinkerVersion, ui64Opt + 2, 1, false );
		fAdd( wsOpt + _DEC_WS_943F72F8_MinorLinkerVersion, woW.MinorLinkerVersion, ui64Opt + 3, 1, false );
		fAdd( wsOpt + _DEC_WS_BB68F636_SizeOfCode, woW.SizeOfCode, ui64Opt + 4, 4, false );
		fAdd( wsOpt + _DEC_WS_C0E5353E_SizeOfInitializedData, woW.SizeOfInitializedData, ui64Opt + 8, 4, false );
		fAdd( wsOpt + _DEC_WS_AC11E99C_SizeOfUninitializedData, woW.SizeOfUninitializedData, ui64Opt + 12, 4, false );
		fAdd( wsOpt + _DEC_WS_CD01EA3A_AddressOfEntryPoint, woW.AddressOfEntryPoint, ui64Opt + 16, 4, false );
		fAdd( wsOpt + _DEC_WS_D793A5D3_BaseOfCode, woW.BaseOfCode, ui64Opt + 20, 4, false );
		if ( _poPe.Is64() ) {
			const MX_COFF_WINDOWS_PE64 & w64 = _poPe.Win64Header();
			fAdd( wsOpt + _DEC_WS_F7F61A55_ImageBase, w64.ImageBase, ui64Opt + 24, 8, false );
			fAdd( wsOpt + _DEC_WS_07ADF8BE_SectionAlignment, w64.SectionAlignment, ui64Opt + 32, 4, false );
			fAdd( wsOpt + _DEC_WS_82D11DF7_FileAlignment, w64.FileAlignment, ui64Opt + 36, 4, false );
			fAdd( wsOpt + _DEC_WS_10871E2F_MajorOperatingSystemVersion, w64.MajorOperatingSystemVersion, ui64Opt + 40, 2, false );
			fAdd( wsOpt + _DEC_WS_BE137968_MinorOperatingSystemVersion, w64.MinorOperatingSystemVersion, ui64Opt + 42, 2, false );
			fAdd( wsOpt + _DEC_WS_7185AF2B_MajorImageVersion, w64.MajorImageVersion, ui64Opt + 44, 2, false );
			fAdd( wsOpt + _DEC_WS_88EA5507_MinorImageVersion, w64.MinorImageVersion, ui64Opt + 46, 2, false );
			fAdd( wsOpt + _DEC_WS_CF63D31C_MajorSubsystemVersion, w64.MajorSubsystemVersion, ui64Opt + 48, 2, false );
			fAdd( wsOpt + _DEC_WS_BBD0084C_MinorSubsystemVersion, w64.MinorSubsystemVersion, ui64Opt + 50, 2, false );
			fAdd( wsOpt + _DEC_WS_0BE89003_Win32VersionValue, w64.Win32VersionValue, ui64Opt + 52, 4, false );
			fAdd( wsOpt + _DEC_WS_F49FF776_SizeOfImage, w64.SizeOfImage, ui64Opt + 56, 4, false );
			fAdd( wsOpt + _DEC_WS_97F1426A_SizeOfHeaders, w64.SizeOfHeaders, ui64Opt + 60, 4, false );
			fAdd( wsOpt + _DEC_WS_1F54FB2C_CheckSum, w64.CheckSum, ui64Opt + 64, 4, true );
			fAdd( wsOpt + _DEC_WS_2DC01B0D_Subsystem, w64.Subsystem, ui64Opt + 68, 2, false );
			fAdd( wsOpt + _DEC_WS_81818514_DllCharacteristics, w64.DllCharacteristics, ui64Opt + 70, 2, false );
			fAdd( wsOpt + _DEC_WS_76D292D2_SizeOfStackReserve, w64.SizeOfStackReserve, ui64Opt + 72, 8, false );
			fAdd( wsOpt + _DEC_WS_7A6E203E_SizeOfStackCommit, w64.SizeOfStackCommit, ui64Opt + 80, 8, false );
			fAdd( wsOpt + _DEC_WS_F1DB2148_SizeOfHeapReserve, w64.SizeOfHeapReserve, ui64Opt + 88, 8, false );
			fAdd( wsOpt + _DEC_WS_7B7E68AF_SizeOfHeapCommit, w64.SizeOfHeapCommit, ui64Opt + 96, 8, false );
			fAdd( wsOpt + _DEC_WS_1B0208B4_LoaderFlags, w64.LoaderFlags, ui64Opt + 104, 4, false );
			fAdd( wsOpt + _DEC_WS_5A44785A_NumberOfRvaAndSizes, w64.NumberOfRvaAndSizes, ui64Opt + 108, 4, false );
		}
		else {
			const MX_COFF_WINDOWS_PE32 & w32 = _poPe.Win32Header();
			fAdd( wsOpt + _DEC_WS_0D756628_BaseOfData, w32.BaseOfData, ui64Opt + 24, 4, false );
			fAdd( wsOpt + _DEC_WS_F7F61A55_ImageBase, w32.ImageBase, ui64Opt + 28, 4, false );
			fAdd( wsOpt + _DEC_WS_07ADF8BE_SectionAlignment, w32.SectionAlignment, ui64Opt + 32, 4, false );
			fAdd( wsOpt + _DEC_WS_82D11DF7_FileAlignment, w32.FileAlignment, ui64Opt + 36, 4, false );
			fAdd( wsOpt + _DEC_WS_10871E2F_MajorOperatingSystemVersion, w32.MajorOperatingSystemVersion, ui64Opt + 40, 2, false );
			fAdd( wsOpt + _DEC_WS_BE137968_MinorOperatingSystemVersion, w32.MinorOperatingSystemVersion, ui64Opt + 42, 2, false );
			fAdd( wsOpt + _DEC_WS_7185AF2B_MajorImageVersion, w32.MajorImageVersion, ui64Opt + 44, 2, false );
			fAdd( wsOpt + _DEC_WS_88EA5507_MinorImageVersion, w32.MinorImageVersion, ui64Opt + 46, 2, false );
			fAdd( wsOpt + _DEC_WS_CF63D31C_MajorSubsystemVersion, w32.MajorSubsystemVersion, ui64Opt + 48, 2, false );
			fAdd( wsOpt + _DEC_WS_BBD0084C_MinorSubsystemVersion, w32.MinorSubsystemVersion, ui64Opt + 50, 2, false );
			fAdd( wsOpt + _DEC_WS_0BE89003_Win32VersionValue, w32.Win32VersionValue, ui64Opt + 52, 4, false );
			fAdd( wsOpt + _DEC_WS_F49FF776_SizeOfImage, w32.SizeOfImage, ui64Opt + 56, 4, false );
			fAdd( wsOpt + _DEC_WS_97F1426A_SizeOfHeaders, w32.SizeOfHeaders, ui64Opt + 60, 4, false );
			fAdd( wsOpt + _DEC_WS_1F54FB2C_CheckSum, w32.CheckSum, ui64Opt + 64, 4, true );
			fAdd( wsOpt + _DEC_WS_2DC01B0D_Subsystem, w32.Subsystem, ui64Opt + 68, 2, false );
			fAdd( wsOpt + _DEC_WS_81818514_DllCharacteristics, w32.DllCharacteristics, ui64Opt + 70, 2, false );
			fAdd( wsOpt + _DEC_WS_76D292D2_SizeOfStackReserve, w32.SizeOfStackReserve, ui64Opt + 72, 4, false );
			fAdd( wsOpt + _DEC_WS_7A6E203E_SizeOfStackCommit, w32.SizeOfStackCommit, ui64Opt + 76, 4, false );
			fAdd( wsOpt + _DEC_WS_F1DB2148_SizeOfHeapReserve, w32.SizeOfHeapReserve, ui64Opt + 80, 4, false );
			fAdd( wsOpt + _DEC_WS_7B7E68AF_SizeOfHeapCommit, w32.SizeOfHeapCommit, ui64Opt + 84, 4, false );
			fAdd( wsOpt + _DEC_WS_1B0208B4_LoaderFlags, w32.LoaderFlags, ui64Opt + 88, 4, false );
			fAdd( wsOpt + _DEC_WS_5A44785A_NumberOfRvaAndSizes, w32.NumberOfRvaAndSizes, ui64Opt + 92, 4, false );
		}
		return vRet;
	}

	/**
	 * Compares two keyed lists and adds items.
	 *
	 * \param _rResult The result.
	 * \param _ui8Category The category.
	 * \param _vA This file's entries.
	 * \param _vB The other file's entries.
	 * \param _bReportSame True to add items for equal entries.
	 * \param _wsPrefix Text placed before each key.
	 **/
	void CPeCompare::CompareKeyed( MX_RESULT &_rResult, uint8_t _ui8Category, std::vector<MX_KEYED> _vA, std::vector<MX_KEYED> _vB, bool _bReportSame, const std::wstring &_wsPrefix ) {
		auto fLess = []( const MX_KEYED &_kA, const MX_KEYED &_kB ) { return _kA.wsKey < _kB.wsKey; };
		std::stable_sort( _vA.begin(), _vA.end(), fLess );
		std::stable_sort( _vB.begin(), _vB.end(), fLess );
		size_t I = 0, J = 0;
		while ( (I < _vA.size() || J < _vB.size()) && _rResult.vItems.size() < g_sMaxItems ) {
			MX_ITEM iItem;
			iItem.ui8Category = _ui8Category;
			if ( J >= _vB.size() || (I < _vA.size() && _vA[I].wsKey < _vB[J].wsKey) ) {
				iItem.ui8Status = MX_S_REMOVED;
				iItem.wsItem = _wsPrefix + _vA[I].wsKey;
				iItem.wsA = _vA[I].wsValue;
				iItem.bOffsetA = _vA[I].ui64Offset != 0;
				iItem.ui64OffsetA = _vA[I].ui64Offset;
				iItem.ui64LengthA = _vA[I].ui64Length;
				++I;
			}
			else if ( I >= _vA.size() || _vB[J].wsKey < _vA[I].wsKey ) {
				iItem.ui8Status = MX_S_ADDED;
				iItem.wsItem = _wsPrefix + _vB[J].wsKey;
				iItem.wsB = _vB[J].wsValue;
				iItem.bOffsetB = _vB[J].ui64Offset != 0;
				iItem.ui64OffsetB = _vB[J].ui64Offset;
				iItem.ui64LengthB = _vB[J].ui64Length;
				++J;
			}
			else {
				iItem.ui8Status = _vA[I].wsValue == _vB[J].wsValue ? MX_S_SAME : MX_S_CHANGED;
				iItem.wsItem = _wsPrefix + _vA[I].wsKey;
				iItem.wsA = _vA[I].wsValue;
				iItem.wsB = _vB[J].wsValue;
				iItem.bOffsetA = _vA[I].ui64Offset != 0;
				iItem.ui64OffsetA = _vA[I].ui64Offset;
				iItem.ui64LengthA = _vA[I].ui64Length;
				iItem.bOffsetB = _vB[J].ui64Offset != 0;
				iItem.ui64OffsetB = _vB[J].ui64Offset;
				iItem.ui64LengthB = _vB[J].ui64Length;
				++I;
				++J;
				if ( iItem.ui8Status == MX_S_SAME && !_bReportSame ) { continue; }
			}
			_rResult.vItems.push_back( std::move( iItem ) );
		}
	}

	/**
	 * Adds an item that compares two values.
	 *
	 * \param _rResult The result.
	 * \param _ui8Category The category.
	 * \param _wsItem What was compared.
	 * \param _wsA This file's value.
	 * \param _wsB The other file's value.
	 * \param _bExpected True if it differs on every build.
	 * \return Returns the item.
	 **/
	CPeCompare::MX_ITEM & CPeCompare::AddPair( MX_RESULT &_rResult, uint8_t _ui8Category, const std::wstring &_wsItem, const std::wstring &_wsA, const std::wstring &_wsB, bool _bExpected ) {
		MX_ITEM iItem;
		iItem.ui8Category = _ui8Category;
		iItem.wsItem = _wsItem;
		iItem.wsA = _wsA;
		iItem.wsB = _wsB;
		iItem.bExpected = _bExpected;
		if ( _wsA.empty() && !_wsB.empty() ) { iItem.ui8Status = MX_S_ADDED; }
		else if ( !_wsA.empty() && _wsB.empty() ) { iItem.ui8Status = MX_S_REMOVED; }
		else { iItem.ui8Status = _wsA == _wsB ? MX_S_SAME : MX_S_CHANGED; }
		_rResult.vItems.push_back( std::move( iItem ) );
		return _rResult.vItems.back();
	}

	/**
	 * Hashes and compares the raw data of a section pair.
	 *
	 * \param _poA This file.
	 * \param _poB The other file.
	 * \param _sSection The section pair.
	 * \param _abCancel Set to stop.
	 **/
	void CPeCompare::CompareSectionData( const CPeObject &_poA, const CPeObject &_poB, MX_SECTION &_sSection, const std::atomic<bool> &_abCancel ) {
		const auto & aA = _poA.Sections()[_sSection.sA];
		const auto & aB = _poB.Sections()[_sSection.sB];
		_sSection.ui64RawA = aA.PointerToRawData < _poA.FileSize() ? std::min<uint64_t>( aA.SizeOfRawData, _poA.FileSize() - aA.PointerToRawData ) : 0;
		_sSection.ui64RawB = aB.PointerToRawData < _poB.FileSize() ? std::min<uint64_t>( aB.SizeOfRawData, _poB.FileSize() - aB.PointerToRawData ) : 0;
		const uint64_t ui64Common = std::min( _sSection.ui64RawA, _sSection.ui64RawB );
		const size_t sChunk = 1024 * 1024;
		std::vector<uint8_t> vBufA( sChunk ), vBufB( sChunk );
		CHashes::MX_SHA256 sShaA, sShaB;
		sShaA.Reset();
		sShaB.Reset();
		uint64_t ui64Diff = 0;
		const uint64_t ui64Max = std::max( _sSection.ui64RawA, _sSection.ui64RawB );
		for ( uint64_t ui64Pos = 0; ui64Pos < ui64Max; ui64Pos += sChunk ) {
			if ( _abCancel ) { return; }
			const uint32_t ui32A = uint32_t( std::min<uint64_t>( sChunk, _sSection.ui64RawA > ui64Pos ? _sSection.ui64RawA - ui64Pos : 0 ) );
			const uint32_t ui32B = uint32_t( std::min<uint64_t>( sChunk, _sSection.ui64RawB > ui64Pos ? _sSection.ui64RawB - ui64Pos : 0 ) );
			const bool bA = !ui32A || _poA.ReadFileBytes( aA.PointerToRawData + ui64Pos, vBufA.data(), ui32A );
			const bool bB = !ui32B || _poB.ReadFileBytes( aB.PointerToRawData + ui64Pos, vBufB.data(), ui32B );
			if ( !bA || !bB ) { return; }
			if ( ui32A ) { sShaA.Update( vBufA.data(), ui32A ); }
			if ( ui32B ) { sShaB.Update( vBufB.data(), ui32B ); }
			const uint32_t ui32Both = std::min( ui32A, ui32B );
			for ( uint32_t I = 0; I < ui32Both; ++I ) {
				if ( vBufA[I] != vBufB[I] ) {
					if ( !_sSection.bFirstDiff ) {
						_sSection.bFirstDiff = true;
						_sSection.ui64FirstDiff = ui64Pos + I;
					}
					++ui64Diff;
				}
			}
		}
		uint8_t ui8A[32], ui8B[32];
		sShaA.Final( ui8A );
		sShaB.Final( ui8B );
		_sSection.bHashEqual = _sSection.ui64RawA == _sSection.ui64RawB && std::memcmp( ui8A, ui8B, 32 ) == 0;
		_sSection.ui64DiffBytes = ui64Diff + (ui64Max - ui64Common);
		if ( !_sSection.bFirstDiff && ui64Max != ui64Common ) {
			_sSection.bFirstDiff = true;
			_sSection.ui64FirstDiff = ui64Common;
		}
		_sSection.dSimilarity = ui64Max ? 1.0 - double( _sSection.ui64DiffBytes ) / double( ui64Max ) : 1.0;
	}

	/**
	 * Compares the files byte by byte and hashes them.
	 *
	 * \param _poA This file.
	 * \param _poB The other file.
	 * \param _rResult The result.
	 * \param _abCancel Set to stop.
	 * \param _aui32Progress Receives the progress.
	 * \param _ui32From The progress at the start.
	 * \param _ui32To The progress at the end.
	 * \return Returns true if the comparison finished.
	 **/
	bool CPeCompare::CompareBytes( const CPeObject &_poA, const CPeObject &_poB, MX_RESULT &_rResult, const std::atomic<bool> &_abCancel, std::atomic<uint32_t> &_aui32Progress, uint32_t _ui32From, uint32_t _ui32To ) {
		const uint64_t ui64SizeA = _poA.FileSize(), ui64SizeB = _poB.FileSize();
		const uint64_t ui64Max = std::max( ui64SizeA, ui64SizeB );
		_rResult.ui64Common = std::min( ui64SizeA, ui64SizeB );
		const size_t sChunk = 1024 * 1024;
		std::vector<uint8_t> vBufA( sChunk ), vBufB( sChunk );
		CHashes::MX_SHA256 sShaA, sShaB;
		sShaA.Reset();
		sShaB.Reset();
		const size_t sMaxRanges = 100000;
		const uint64_t ui64Merge = 16;
		bool bOpen = false;
		MX_RANGE rCur;
		uint64_t ui64LastDiff = 0;
		for ( uint64_t ui64Pos = 0; ui64Pos < ui64Max; ui64Pos += sChunk ) {
			if ( _abCancel ) { return false; }
			const uint32_t ui32A = uint32_t( std::min<uint64_t>( sChunk, ui64SizeA > ui64Pos ? ui64SizeA - ui64Pos : 0 ) );
			const uint32_t ui32B = uint32_t( std::min<uint64_t>( sChunk, ui64SizeB > ui64Pos ? ui64SizeB - ui64Pos : 0 ) );
			if ( ui32A && !_poA.ReadFileBytes( ui64Pos, vBufA.data(), ui32A ) ) { return false; }
			if ( ui32B && !_poB.ReadFileBytes( ui64Pos, vBufB.data(), ui32B ) ) { return false; }
			if ( ui32A ) { sShaA.Update( vBufA.data(), ui32A ); }
			if ( ui32B ) { sShaB.Update( vBufB.data(), ui32B ); }
			const uint32_t ui32Both = std::min( ui32A, ui32B );
			for ( uint32_t I = 0; I < ui32Both; ++I ) {
				if ( vBufA[I] == vBufB[I] ) { continue; }
				const uint64_t ui64Off = ui64Pos + I;
				++_rResult.ui64DiffBytes;
				if ( bOpen && ui64Off - ui64LastDiff <= ui64Merge ) {
					rCur.ui64Length = ui64Off - rCur.ui64Offset + 1;
					++rCur.ui64Differing;
				}
				else {
					if ( bOpen ) {
						if ( _rResult.vRanges.size() < sMaxRanges ) { _rResult.vRanges.push_back( rCur ); }
						else { _rResult.bRangesCapped = true; }
					}
					bOpen = true;
					rCur.ui64Offset = ui64Off;
					rCur.ui64Length = 1;
					rCur.ui64Differing = 1;
				}
				ui64LastDiff = ui64Off;
			}
			_aui32Progress = _ui32From + uint32_t( double( std::min( ui64Pos + sChunk, ui64Max ) ) / double( std::max<uint64_t>( ui64Max, 1 ) ) * double( _ui32To - _ui32From ) );
		}
		if ( bOpen ) {
			if ( _rResult.vRanges.size() < sMaxRanges ) { _rResult.vRanges.push_back( rCur ); }
			else { _rResult.bRangesCapped = true; }
		}
		sShaA.Final( _rResult.ui8ShaA );
		sShaB.Final( _rResult.ui8ShaB );
		_rResult.bHashed = true;
		_rResult.bIdentical = ui64SizeA == ui64SizeB && std::memcmp( _rResult.ui8ShaA, _rResult.ui8ShaB, 32 ) == 0;
		return true;
	}

	/**
	 * Converts ASCII text to a wide string.
	 *
	 * \param _sText The text.
	 * \return Returns the wide string.
	 **/
	std::wstring CPeCompare::Wide( const std::string &_sText ) {
		std::wstring wsRet;
		wsRet.reserve( _sText.size() );
		for ( char cC : _sText ) {
			const uint8_t ui8C = uint8_t( cC );
			wsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
		}
		return wsRet;
	}

	/**
	 * Converts text to lower case.
	 *
	 * \param _wsText The text.
	 * \return Returns the lower-case text.
	 **/
	std::wstring CPeCompare::Lower( const std::wstring &_wsText ) {
		std::wstring wsRet = _wsText;
		for ( auto & aC : wsRet ) {
			if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
		}
		return wsRet;
	}

}	// namespace mx
