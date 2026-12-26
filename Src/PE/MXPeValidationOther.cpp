#include "MXPeValidation.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeDebugInfo.h"
#include "MXPeDotNet.h"
#include "MXPeEntropy.h"
#include "MXPeExceptions.h"
#include "MXPeLoadConfig.h"
#include "MXPeRelocations.h"
#include "MXPeRichHeader.h"
#include "MXPeTls.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace mx {

	namespace {

		typedef CPeValidation											V;

		std::wstring													H8( uint64_t _ui64Value ) { return V::Hex( _ui64Value, 8 ); }

		std::wstring													Ent( double _dValue ) {
			const uint64_t ui64H = uint64_t( _dValue * 100.0 + 0.5 );
			std::wstring wsFrac = std::to_wstring( ui64H % 100 );
			if ( wsFrac.size() < 2 ) { wsFrac.insert( wsFrac.begin(), L'0' ); }
			return std::to_wstring( ui64H / 100 ) + std::wstring( 1, L'.' ) + wsFrac;
		}

	}	// namespace

	// == Functions.
	/**
	 * Checks the base relocations, the exception table, TLS, the load configuration, and debug information.
	 **/
	void CPeValidation::CheckDirectories() {
		const CPeObject & poPe = (*m_ppoPe);
		const auto & vDirs = poPe.DataDirectory();
		struct MX_SOURCE {
			uint8_t														ui8Category;
			uint32_t													ui32Dir;
			uint8_t														ui8Page;
			uint32_t													ui32Checks;
			std::function<std::wstring ( uint32_t )>					fName;
			std::function<void ( uint32_t, uint32_t &, size_t &, std::wstring & )>
																		fCheck;
			std::wstring												wsNone;
		};
		CPeRelocations rRelocs;
		CPeExceptions eExcept;
		CPeTls tTls;
		CPeLoadConfig lcConfig;
		CPeDebugInfo diDebug;
		auto fHas = [&]( uint32_t _ui32Dir ) { return vDirs.size() > _ui32Dir && vDirs[_ui32Dir].VirtualAddress && vDirs[_ui32Dir].Size; };
		const std::vector<MX_SOURCE> vSources = {
			{ MX_C_RELOCATIONS, MX_IMAGE_DIRECTORY_ENTRY_BASERELOC, MX_PG_RELOCATIONS, CPeRelocations::MX_C_TOTAL, []( uint32_t _ui32C ) { return CPeRelocations::CheckName( _ui32C ); },
				[&]( uint32_t _ui32C, uint32_t &_ui32R, size_t &_sN, std::wstring &_wsD ) { const auto & aC = rRelocs.Check( _ui32C ); _ui32R = aC.ui32Result; _sN = aC.sCount; _wsD = aC.wsDetails; },
				_DEC_WS_CE242CEB_The_image_has_no_base_relocations },
			{ MX_C_EXCEPTIONS, MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION, MX_PG_EXCEPTIONS, CPeExceptions::MX_C_TOTAL, []( uint32_t _ui32C ) { return CPeExceptions::CheckName( _ui32C ); },
				[&]( uint32_t _ui32C, uint32_t &_ui32R, size_t &_sN, std::wstring &_wsD ) { const auto & aC = eExcept.Check( _ui32C ); _ui32R = aC.ui32Result; _sN = aC.sCount; _wsD = aC.wsDetails; },
				_DEC_WS_E08D9ED9_The_image_has_no_exception_table },
			{ MX_C_TLS, MX_IMAGE_DIRECTORY_ENTRY_TLS, MX_PG_TLS, CPeTls::MX_C_TOTAL, []( uint32_t _ui32C ) { return CPeTls::CheckName( _ui32C ); },
				[&]( uint32_t _ui32C, uint32_t &_ui32R, size_t &_sN, std::wstring &_wsD ) { const auto & aC = tTls.Check( _ui32C ); _ui32R = aC.ui32Result; _sN = aC.sCount; _wsD = aC.wsDetails; },
				_DEC_WS_7287E669_The_image_has_no_TLS_directory },
			{ MX_C_LOAD_CONFIG, MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG, MX_PG_LOAD_CONFIG, CPeLoadConfig::MX_C_TOTAL, []( uint32_t _ui32C ) { return CPeLoadConfig::CheckName( _ui32C ); },
				[&]( uint32_t _ui32C, uint32_t &_ui32R, size_t &_sN, std::wstring &_wsD ) { const auto & aC = lcConfig.Check( _ui32C ); _ui32R = aC.ui32Result; _sN = aC.sCount; _wsD = aC.wsDetails; },
				_DEC_WS_2C4CDBDE_The_image_has_no_load_configuration },
			{ MX_C_DEBUG, MX_IMAGE_DIRECTORY_ENTRY_DEBUG, MX_PG_DEBUG, CPeDebugInfo::MX_C_TOTAL, []( uint32_t _ui32C ) { return CPeDebugInfo::CheckName( _ui32C ); },
				[&]( uint32_t _ui32C, uint32_t &_ui32R, size_t &_sN, std::wstring &_wsD ) { const auto & aC = diDebug.Check( _ui32C ); _ui32R = aC.ui32Result; _sN = aC.sCount; _wsD = aC.wsDetails; },
				_DEC_WS_DBD6554C_The_image_has_no_debug_directory },
		};
		for ( const auto & aSrc : vSources ) {
			if ( Cancelled() ) { return; }
			std::vector<std::pair<uint16_t, std::wstring>> vRules;
			for ( uint32_t I = 0; I < aSrc.ui32Checks; ++I ) { vRules.push_back( { uint16_t( I + 1 ), aSrc.fName( I ) } ); }
			if ( !fHas( aSrc.ui32Dir ) ) {
				for ( const auto & aRule : vRules ) {
					if ( !Begin( aSrc.ui8Category, aRule.first, MX_P_STRUCTURAL, aRule.second ) ) { continue; }
					NotApplicable( aSrc.wsNone, aSrc.ui8Page );
				}
				continue;
			}
			uint32_t ui32Prereq = 0;
			std::wstring wsWhy;
			if ( DirBlocked( aSrc.ui32Dir, ui32Prereq, wsWhy ) ) {
				BlockAll( aSrc.ui8Category, vRules, ui32Prereq, wsWhy, aSrc.ui8Page );
				continue;
			}
			const uint32_t ui32Rva = vDirs[aSrc.ui32Dir].VirtualAddress;
			const size_t sSect = SectionOfRva( ui32Rva );
			if ( sSect < m_vSectionTruncated.size() && m_vSectionTruncated[sSect] && !RangeInFile( ui32Rva, vDirs[aSrc.ui32Dir].Size ) ) {
				BlockAll( aSrc.ui8Category, vRules, Key( MX_C_SECTIONS, 4 ), SectionName( sSect ) + _DEC_WS_02B19A59___required_physical_bytes_are_missing, aSrc.ui8Page );
				continue;
			}
			switch ( aSrc.ui8Category ) {
				case MX_C_RELOCATIONS : { rRelocs.Load( poPe ); break; }
				case MX_C_EXCEPTIONS : { eExcept.Load( poPe ); break; }
				case MX_C_TLS : { tTls.Load( poPe ); break; }
				case MX_C_LOAD_CONFIG : { lcConfig.Load( poPe ); break; }
				default : { diDebug.Load( poPe ); }
			}
			uint64_t ui64Off = 0;
			const bool bOff = DirOffset( aSrc.ui32Dir, ui64Off );
			for ( uint32_t I = 0; I < aSrc.ui32Checks; ++I ) {
				uint32_t ui32Result = 4;
				size_t sCount = 0;
				std::wstring wsDetails;
				aSrc.fCheck( I, ui32Result, sCount, wsDetails );
				if ( aSrc.ui8Category == MX_C_DEBUG && ui32Result == 1 && (I == CPeDebugInfo::MX_C_SYMBOL_IDENTITY || I == CPeDebugInfo::MX_C_SYMBOL_CHECKSUM) ) {
					if ( Begin( aSrc.ui8Category, uint16_t( I + 1 ), MX_P_STRUCTURAL, vRules[I].second ) ) {
						MX_RESULT & rRes = Add( MX_S_NOT_EVALUATED, vRules[I].second + _DEC_WS_A25FE9CD___no_symbol_file_was_examined, aSrc.ui8Page );
						rRes.wsExplanation = wsDetails;
						rRes.wsAction = _DEC_WS_CFF56B94_Use_Find_Symbols_on_the_Debug_page__then_run_validation_again_;
						m_sRule = SIZE_MAX;
					}
					continue;
				}
				FromCheck( aSrc.ui8Category, uint16_t( I + 1 ), MX_P_STRUCTURAL, vRules[I].second, ui32Result, sCount, wsDetails, bOff, ui64Off, vDirs[aSrc.ui32Dir].Size, aSrc.ui8Page );
			}
		}
	}

	/**
	 * Checks the attribute certificate table and the signatures.
	 **/
	void CPeValidation::CheckSignatures() {
		const CPeObject & poPe = (*m_ppoPe);
		const std::vector<std::pair<uint16_t, std::wstring>> vRules = {
			{ 1, _DEC_WS_069966D1_Certificate_table_bounds }, { 2, _DEC_WS_68C88E1F_Certificate_record_lengths_and_alignment }, { 3, _DEC_WS_E1D08606_Certificate_type_and_revision }, { 4, _DEC_WS_75E3FCD5_Authenticode_content_parsing },
			{ 5, CPeSignatures::CheckName( CPeSignatures::MX_CK_IMAGE_DIGEST ) }, { 6, CPeSignatures::CheckName( CPeSignatures::MX_CK_CMS_SIGNATURE ) },
			{ 7, CPeSignatures::CheckName( CPeSignatures::MX_CK_CERT_CHAIN ) }, { 8, CPeSignatures::CheckName( CPeSignatures::MX_CK_CERT_VALIDITY ) },
			{ 9, CPeSignatures::CheckName( CPeSignatures::MX_CK_TIMESTAMP ) }, { 10, CPeSignatures::CheckName( CPeSignatures::MX_CK_REVOCATION ) },
			{ 11, CPeSignatures::CheckName( CPeSignatures::MX_CK_SIGNING_POLICY ) },
		};
		const auto & vDirs = poPe.DataDirectory();
		const bool bTable = vDirs.size() > 4 && vDirs[4].VirtualAddress && vDirs[4].Size;
		if ( !bTable ) {
			for ( const auto & aRule : vRules ) {
				if ( !Begin( MX_C_SIGNATURES, aRule.first, aRule.first >= 5 ? MX_P_RECOMMENDED : MX_P_STRUCTURAL, aRule.second ) ) { continue; }
				NotApplicable( _DEC_WS_F7E3693D_The_file_is_not_signed__it_has_no_certificate_table_, MX_PG_SIGNATURES );
			}
			return;
		}
		uint32_t ui32Prereq = 0;
		std::wstring wsWhy;
		if ( DirBlocked( 4, ui32Prereq, wsWhy ) ) {
			BlockAll( MX_C_SIGNATURES, vRules, ui32Prereq, wsWhy, MX_PG_SIGNATURES );
			return;
		}
		CPeSignatures psSigs;
		if ( m_poOptions->thTrust ) { psSigs.SetTrustHook( m_poOptions->thTrust ); }
		psSigs.Load( poPe );
		const auto & vEntries = psSigs.Entries();
		const auto & vSigs = psSigs.Signatures();

		if ( Begin( MX_C_SIGNATURES, 1, MX_P_STRUCTURAL, vRules[0].second ) ) {
			const uint64_t ui64Start = vDirs[4].VirtualAddress, ui64End = ui64Start + vDirs[4].Size;
			if ( ui64Start & 7 ) {
				MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_3BEF1D43_The_certificate_table_is_not_8_byte_aligned, MX_PG_SIGNATURES );
				rRes.wsField = _DEC_WS_C5B3D45F_IMAGE_DATA_DIRECTORY_4___Certificate_;
				rRes.bOffset = true;
				rRes.ui64Offset = DirField( 4 );
				rRes.ui64Length = 8;
				rRes.wsObserved = H8( ui64Start );
				rRes.wsExpected = _DEC_WS_220A4B9B_A_multiple_of_8;
				rRes.wsExplanation = _DEC_WS_186EB176_The_Authenticode_specification_requires_quadword_alignment__WinVerifyTrust___rejects_misaligned_tables_;
			}
			if ( ui64End < poPe.FileSize() && m_poOptions->ui8Profile >= MX_P_RECOMMENDED ) {
				MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_0F017277_Data_follows_the_certificate_table, MX_PG_SIGNATURES );
				rRes.wsField = _DEC_WS_0B59D20D_Certificate_table;
				rRes.bOffset = true;
				rRes.ui64Offset = ui64End;
				rRes.ui64Length = poPe.FileSize() - ui64End;
				rRes.wsObserved = Dec( poPe.FileSize() - ui64End ) + _DEC_WS_CEBE9FD6__bytes_after_the_table;
				rRes.wsExpected = _DEC_WS_4606AB9A_The_table_at_the_end_of_the_file;
				rRes.wsExplanation = _DEC_WS_1777189C_Bytes_after_the_certificate_table_are_not_covered_by_the_image_digest__so_they_can_be_changed_without_breaking_the_signature_;
			}
			End( _DEC_WS_0DD7AE2D_The_certificate_table_is_inside_the_file_and_aligned, MX_PG_SIGNATURES );
		}

		if ( Begin( MX_C_SIGNATURES, 2, MX_P_STRUCTURAL, vRules[1].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( !eE.bHeader || eE.ui32Length < 8 || uint64_t( eE.ui32Length ) - 8 > eE.ui64Available ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_350FFF26_A_certificate_record_s_length_is_invalid, MX_PG_SIGNATURES );
					rRes.wsField = _DEC_WS_6B8703C5_WIN_CERTIFICATE_ + std::to_wstring( I + 1 ) + _DEC_WS_AE85ECCE__dwLength;
					rRes.bOffset = true;
					rRes.ui64Offset = eE.ui64Offset;
					rRes.ui64Length = 4;
					rRes.wsObserved = Dec( eE.ui32Length );
					rRes.wsExpected = _DEC_WS_35F1C564_8_to_the_end_of_the_table;
					rRes.wsExplanation = _DEC_WS_74E21459_The_record_extends_past_the_certificate_table__so_it_cannot_be_parsed_;
				}
				else if ( !eE.bAligned ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_D6FFC260_A_certificate_record_is_not_8_byte_aligned, MX_PG_SIGNATURES );
					rRes.wsField = _DEC_WS_6B8703C5_WIN_CERTIFICATE_ + std::to_wstring( I + 1 );
					rRes.bOffset = true;
					rRes.ui64Offset = eE.ui64Offset;
					rRes.ui64Length = 8;
					rRes.wsExplanation = _DEC_WS_2E47D315_Each_record_must_start_on_a_quadword_boundary_;
				}
			}
			End( _DEC_WS_73953E5F_Every_certificate_record_has_a_valid_length, MX_PG_SIGNATURES );
		}

		if ( Begin( MX_C_SIGNATURES, 3, MX_P_RECOMMENDED, vRules[2].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( !eE.bHeader ) { continue; }
				if ( eE.ui16Revision != 0x0200 && eE.ui16Revision != 0x0100 ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_B53ED60E_A_certificate_record_has_an_unknown_revision, MX_PG_SIGNATURES );
					rRes.wsField = _DEC_WS_6B8703C5_WIN_CERTIFICATE_ + std::to_wstring( I + 1 ) + _DEC_WS_C9226D49__wRevision;
					rRes.bOffset = true;
					rRes.ui64Offset = eE.ui64Offset + 4;
					rRes.ui64Length = 2;
					rRes.wsObserved = Hex( eE.ui16Revision, 4 );
					rRes.wsExpected = _DEC_WS_53E38B33_0x0200__WIN_CERT_REVISION_2_0_;
				}
				if ( eE.ui16Type != 0x0002 ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_1CA9B5D4_A_certificate_record_is_not_a_PKCS__7_signature, MX_PG_SIGNATURES );
					rRes.wsField = _DEC_WS_6B8703C5_WIN_CERTIFICATE_ + std::to_wstring( I + 1 ) + _DEC_WS_530390B2__wCertificateType;
					rRes.bOffset = true;
					rRes.ui64Offset = eE.ui64Offset + 6;
					rRes.ui64Length = 2;
					rRes.wsObserved = CPeSignatures::TypeName( eE.ui16Type );
					rRes.wsExpected = _DEC_WS_972BCCF8_WIN_CERT_TYPE_PKCS_SIGNED_DATA;
					rRes.wsExplanation = _DEC_WS_39A1667B_Windows_verifies_only_PKCS__7_Authenticode_records_;
				}
			}
			End( _DEC_WS_33D3937C_Every_record_is_a_revision_2_PKCS__7_signature, MX_PG_SIGNATURES );
		}

		if ( Begin( MX_C_SIGNATURES, 4, MX_P_STRUCTURAL, vRules[3].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( eE.bHeader && eE.ui16Type == 2 && !eE.bParsed ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_2401B4CA_A_signature_cannot_be_parsed, MX_PG_SIGNATURES );
					rRes.wsField = _DEC_WS_6B8703C5_WIN_CERTIFICATE_ + std::to_wstring( I + 1 );
					rRes.bOffset = true;
					rRes.ui64Offset = eE.ui64Offset + 8;
					rRes.ui64Length = eE.ui64Available;
					rRes.wsExplanation = _DEC_WS_3BA75E9D_The_record_does_not_contain_valid_DER_encoded_PKCS__7_data_;
				}
				if ( eE.ui64Trailing ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_01F3F41D_Nonzero_data_follows_a_signature_inside_its_record, MX_PG_SIGNATURES );
					rRes.wsField = _DEC_WS_6B8703C5_WIN_CERTIFICATE_ + std::to_wstring( I + 1 );
					rRes.bOffset = true;
					rRes.ui64Offset = eE.ui64Offset + 8 + eE.ui64Encoded;
					rRes.ui64Length = eE.ui64Trailing + eE.ui64ZeroPadding;
					rRes.wsObserved = Dec( eE.ui64Trailing ) + _DEC_WS_A4AD5308__nonzero_bytes;
					rRes.wsExplanation = _DEC_WS_CF86E446_Data_appended_after_the_PKCS__7_object_is_not_signed__it_is_a_known_way_to_smuggle_configuration_into_signed_installers_;
				}
			}
			for ( const auto & aIssue : psSigs.Issues() ) {
				if ( aIssue.ui8Kind != CPeSignatures::MX_IK_STRUCTURE ) { continue; }
				MX_RESULT & rRes = Add( aIssue.ui8Severity == CPeSignatures::MX_SV_ERROR ? MX_S_ERROR : (aIssue.ui8Severity == CPeSignatures::MX_SV_WARNING ? MX_S_WARNING : MX_S_INFO), aIssue.wsText, MX_PG_SIGNATURES );
				rRes.wsField = _DEC_WS_28F57FE2_Authenticode_structure;
				rRes.bOffset = aIssue.bOffset;
				rRes.ui64Offset = aIssue.ui64Offset;
				rRes.wsExplanation = aIssue.wsText;
			}
			End( _DEC_WS_31EE6145_Every_signature_parsed, MX_PG_SIGNATURES );
		}

		const uint32_t ui32Checks[7] = { CPeSignatures::MX_CK_IMAGE_DIGEST, CPeSignatures::MX_CK_CMS_SIGNATURE, CPeSignatures::MX_CK_CERT_CHAIN, CPeSignatures::MX_CK_CERT_VALIDITY,
			CPeSignatures::MX_CK_TIMESTAMP, CPeSignatures::MX_CK_REVOCATION, CPeSignatures::MX_CK_SIGNING_POLICY };
		std::vector<CPeSignatures::MX_RESULTS> vResults;
		bool bVerify = false;
		for ( uint32_t I = 0; I < 7; ++I ) { bVerify = bVerify || m_poOptions->ui8Profile >= MX_P_RECOMMENDED; }
		if ( bVerify ) {
			for ( size_t S = 0; S < vSigs.size() && !Cancelled(); ++S ) {
				try {
					vResults.push_back( psSigs.Verify( S, m_poOptions->sSignatureSettings, (*m_pabCancel) ) );
				}
				catch ( ... ) { vResults.push_back( CPeSignatures::MX_RESULTS() ); }
			}
		}
		for ( uint32_t C = 0; C < 7; ++C ) {
			if ( !Begin( MX_C_SIGNATURES, uint16_t( 5 + C ), MX_P_RECOMMENDED, vRules[4+C].second ) ) { continue; }
			if ( vSigs.empty() ) {
				NotEvaluated( Key( MX_C_SIGNATURES, 4 ), vRules[4+C].second + _DEC_WS_445C85DE___no_signature_could_be_parsed, MX_PG_SIGNATURES );
				continue;
			}
			for ( size_t S = 0; S < vSigs.size() && S < vResults.size(); ++S ) {
				const uint8_t ui8State = vResults[S].ui8States[ui32Checks[C]];
				const std::wstring & wsDetail = vResults[S].wsDetails[ui32Checks[C]];
				const std::wstring wsName = vSigs[S].wsPath.size() ? vSigs[S].wsPath : std::wstring( _DEC_WS_A7443592_Signature_ + std::to_wstring( S + 1 ) );
				uint8_t ui8Status = MX_S_NOT_EVALUATED;
				std::wstring wsFinding;
				switch ( ui8State ) {
					case CPeSignatures::MX_S_PASS : {
						ui8Status = MX_S_PASSED;
						wsFinding = wsName + _DEC_WS_5F1EEC4E___ + vRules[4+C].second + _DEC_WS_80C95606__passed;
						break;
					}
					case CPeSignatures::MX_S_FAIL : {
						const bool bHard = ui32Checks[C] == CPeSignatures::MX_CK_IMAGE_DIGEST || ui32Checks[C] == CPeSignatures::MX_CK_CMS_SIGNATURE;
						ui8Status = bHard ? MX_S_ERROR : MX_S_WARNING;
						wsFinding = wsName + _DEC_WS_5F1EEC4E___ + vRules[4+C].second + _DEC_WS_7D98E436__failed;
						break;
					}
					case CPeSignatures::MX_S_ABSENT : {
						ui8Status = ui32Checks[C] == CPeSignatures::MX_CK_TIMESTAMP ? MX_S_INFO : MX_S_NOT_APPLICABLE;
						wsFinding = wsName + _DEC_WS_5F1EEC4E___ + (ui32Checks[C] == CPeSignatures::MX_CK_TIMESTAMP ? std::wstring( _DEC_WS_B00CC812_not_timestamped ) : vRules[4+C].second + _DEC_WS_75437EB2__not_present);
						break;
					}
					default : {
						ui8Status = MX_S_NOT_EVALUATED;
						wsFinding = wsName + _DEC_WS_5F1EEC4E___ + vRules[4+C].second + (ui8State == CPeSignatures::MX_S_UNKNOWN ? std::wstring( _DEC_WS_E6123064__could_not_be_determined ) : std::wstring( _DEC_WS_2E1C37C2__was_not_checked ));
					}
				}
				MX_RESULT & rRes = Add( ui8Status, wsFinding, MX_PG_SIGNATURES );
				rRes.wsField = wsName;
				rRes.bOffset = true;
				rRes.ui64Offset = vSigs[S].ui64Offset;
				rRes.ui64Length = vSigs[S].ui64Size;
				rRes.ui64Target = S;
				rRes.wsObserved = wsDetail;
				rRes.wsExplanation = wsDetail.size() ? wsDetail : rRes.wsFinding;
				if ( ui8Status == MX_S_ERROR ) { rRes.wsAction = _DEC_WS_9B5BADC5_Do_not_trust_the_file___The_signed_contents_were_changed_or_the_signature_is_forged_; }
				else if ( ui8Status == MX_S_WARNING ) { rRes.wsAction = _DEC_WS_402A3325_Review_the_certificate_details_on_the_Digital_Signatures_page_; }
				else if ( ui8State == CPeSignatures::MX_S_ABSENT && ui32Checks[C] == CPeSignatures::MX_CK_TIMESTAMP ) { rRes.wsExplanation = _DEC_WS_2E73EDE8_Without_a_timestamp_the_signature_becomes_invalid_when_the_signing_certificate_expires_; }
			}
			m_sRule = SIZE_MAX;
		}
	}

	/**
	 * Checks entropy.
	 **/
	void CPeValidation::CheckEntropy( std::atomic<uint32_t> &_aui32Progress, uint32_t _ui32From, uint32_t _ui32To ) {
		const CPeObject & poPe = (*m_ppoPe);
		const std::vector<std::pair<uint16_t, std::wstring>> vRules = {
			{ 1, _DEC_WS_18C3317E_High_entropy_executable_sections }, { 2, _DEC_WS_46F7F20D_High_entropy_non_executable_regions }, { 3, _DEC_WS_DDDAF83B_Unusually_low_entropy_sections }, { 4, _DEC_WS_BB2C45E4_Large_repeated_byte_regions },
			{ 5, _DEC_WS_EB9F5CEA_Large_zero_filled_regions }, { 6, _DEC_WS_63B77F09_Entropy_changes_within_sections }, { 7, _DEC_WS_8283CC8E_High_entropy_trailing_data }, { 8, _DEC_WS_DD53CF14_Entropy_in_alignment_gaps },
		};
		const uint8_t ui8Profiles[8] = { MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_STRICT, MX_P_STRICT, MX_P_RECOMMENDED, MX_P_STRICT };
		if ( m_poOptions->ui8Profile < MX_P_RECOMMENDED ) {
			for ( size_t I = 0; I < vRules.size(); ++I ) { Begin( MX_C_ENTROPY, vRules[I].first, ui8Profiles[I], vRules[I].second ); }
			return;
		}
		std::vector<CPeEntropy::MX_REGION> vRegions = CPeEntropy::BuildRegions( poPe );
		CPeEntropy::MX_PARAMS pParams;
		pParams.ui64Start = 0;
		pParams.ui64Size = poPe.FileSize();
		pParams.ui32Window = 4096;
		pParams.ui32StrideDiv = 1;
		pParams.bRegions = true;
		CPeEntropy::MX_RESULT rEnt;
		std::atomic<uint64_t> aui64Done { 0 };
		std::atomic<bool> abStop { false };
		const uint64_t ui64Work = std::max<uint64_t>( CPeEntropy::WorkSize( poPe.FileSize(), pParams ), 1 );
		std::thread tWatch( [&]() {
			while ( !abStop ) {
				const uint64_t ui64D = std::min( aui64Done.load(), ui64Work );
				_aui32Progress = _ui32From + uint32_t( double( ui64D ) / double( ui64Work ) * double( _ui32To - _ui32From ) );
				std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
			}
		} );
		bool bOk = false;
		try {
			bOk = CPeEntropy::Analyze( poPe.GetPath(), poPe.FileSize(), vRegions, pParams, rEnt, (*m_pabCancel), aui64Done ) && rEnt.bOk && rEnt.bRegions;
		}
		catch ( ... ) { bOk = false; }
		abStop = true;
		tWatch.join();
		if ( !bOk ) {
			for ( size_t I = 0; I < vRules.size(); ++I ) {
				if ( !Begin( MX_C_ENTROPY, vRules[I].first, ui8Profiles[I], vRules[I].second ) ) { continue; }
				NotEvaluated( 0, vRules[I].second + _DEC_WS_93656C3E___the_entropy_analysis_could_not_be_completed, MX_PG_ENTROPY );
			}
			return;
		}
		const auto & vStats = rEnt.vRegions;
		auto fRegion = [&]( uint8_t _ui8Status, const std::wstring &_wsFinding, const CPeEntropy::MX_REGION &_rReg ) -> MX_RESULT & {
			MX_RESULT & rRes = Add( _ui8Status, _wsFinding, MX_PG_ENTROPY );
			rRes.wsField = _rReg.wsName;
			rRes.bOffset = true;
			rRes.ui64Offset = _rReg.ui64Offset;
			rRes.ui64Length = _rReg.ui64Size;
			rRes.wsObserved = _DEC_WS_3E50B552_Entropy_ + Ent( _rReg.dEntropy ) + _DEC_WS_E39FB7B5__bits_byte__windows_ + Ent( _rReg.dMin ) + std::wstring( 1, wchar_t( 0x2013 ) ) + Ent( _rReg.dMax ) + _DEC_WS_90B077E1__;
			rRes.ui64Target = _rReg.ui64Offset;
			return rRes;
		};
		auto fIsExec = [&]( const CPeEntropy::MX_REGION &_rReg ) { return _rReg.ui8Kind == CPeEntropy::MX_RK_SECTION && (_rReg.ui32Characteristics & 0x20000000); };

		if ( Begin( MX_C_ENTROPY, 1, ui8Profiles[0], vRules[0].second ) ) {
			for ( const auto & aR : vStats ) {
				if ( fIsExec( aR ) && aR.bStats && aR.ui64Size >= 1024 && aR.dEntropy >= 7.2 ) {
					MX_RESULT & rRes = fRegion( MX_S_WARNING, _DEC_WS_7B1C7982_High_entropy_executable_section, aR );
					rRes.wsExpected = _DEC_WS_2D6C4CF4_Below_about_7_0_for_compiled_code;
					rRes.wsExplanation = _DEC_WS_4224AEA3_Compiled_machine_code_rarely_exceeds_6_5_bits_per_byte___Values_near_8_mean_the_section_is_compressed_or_encrypted__typically_by_a_packer_that_unpacks_it_at_run_time_;
					rRes.wsAction = _DEC_WS_95D748AF_Check_the_file_for_a_packer_signature_and_inspect_the_entry_point_;
				}
			}
			End( _DEC_WS_CD1BB16C_No_executable_section_has_unusually_high_entropy, MX_PG_ENTROPY );
		}

		if ( Begin( MX_C_ENTROPY, 2, ui8Profiles[1], vRules[1].second ) ) {
			for ( const auto & aR : vStats ) {
				if ( aR.ui8Kind == CPeEntropy::MX_RK_SECTION && !fIsExec( aR ) && aR.bStats && aR.ui64Size >= 4096 && aR.dMax >= 7.8 ) {
					MX_RESULT & rRes = fRegion( MX_S_INFO, aR.dEntropy >= 7.5 ? _DEC_WS_C88C05E0_High_entropy_data_section : _DEC_WS_13AFA02E_High_entropy_window_detected_in_a_data_section, aR );
					rRes.wsExplanation = _DEC_WS_C86E51FB_Compressed_images__PNG__JPEG___archives__and_encrypted_blobs_have_entropy_near_8___This_is_normal_for_resources_but_can_also_hide_an_encrypted_payload_;
					rRes.wsAction = _DEC_WS_15C3D6A9_Open_the_Entropy_page_to_locate_the_high_entropy_windows_;
				}
			}
			End( _DEC_WS_6BFC3268_No_data_section_has_high_entropy_windows, MX_PG_ENTROPY );
		}

		if ( Begin( MX_C_ENTROPY, 3, ui8Profiles[2], vRules[2].second ) ) {
			for ( const auto & aR : vStats ) {
				if ( fIsExec( aR ) && aR.bStats && aR.ui64Size >= 4096 && aR.dEntropy < 1.0 ) {
					MX_RESULT & rRes = fRegion( MX_S_INFO, _DEC_WS_8A189E65_Executable_section_with_very_low_entropy, aR );
					rRes.wsExplanation = _DEC_WS_54E92794_An_executable_section_that_is_mostly_one_byte_value_contains_little_real_code__it_may_be_reserved_space_filled_at_run_time_by_an_unpacker_;
				}
			}
			End( _DEC_WS_217D17F9_No_executable_section_is_nearly_empty, MX_PG_ENTROPY );
		}

		const std::vector<CPeEntropy::MX_RUN> vRuns = CPeEntropy::Runs( rEnt.vWindows, 0.05, 7.99, vStats );
		auto fFlat = [&]( bool _bZero ) {
			for ( const auto & aRun : vRuns ) {
				if ( aRun.ui8Class != CPeEntropy::MX_C_LOW || aRun.ui64End - aRun.ui64Start < 0x10000 ) { continue; }
				uint8_t ui8B = 0;
				if ( !poPe.ReadFileBytes( aRun.ui64Start, &ui8B, 1 ) ) { continue; }
				if ( (ui8B == 0) != _bZero ) { continue; }
				MX_RESULT & rRes = Add( MX_S_INFO, _bZero ? _DEC_WS_9E00A590_Large_zero_filled_region : _DEC_WS_286897E0_Large_repeated_byte_region, MX_PG_ENTROPY );
				rRes.wsField = aRun.sRegion < vStats.size() ? vStats[aRun.sRegion].wsName : std::wstring( _DEC_WS_0EE8E6BE_Several_regions );
				rRes.bOffset = true;
				rRes.ui64Offset = aRun.ui64Start;
				rRes.ui64Length = aRun.ui64End - aRun.ui64Start;
				rRes.wsObserved = Dec( aRun.ui64End - aRun.ui64Start ) + _DEC_WS_7841773B__bytes_of_ + Hex( ui8B, 2 );
				rRes.wsExplanation = _bZero ? _DEC_WS_151945F9_Large_runs_of_zeros_are_usually_padding_or_uninitialized_data_stored_in_the_file_ : _DEC_WS_582725DF_Long_runs_of_one_nonzero_byte_value_are_unusual__they_may_be_filler_or_an_encoded_marker_;
				rRes.ui64Target = aRun.ui64Start;
			}
		};
		if ( Begin( MX_C_ENTROPY, 4, ui8Profiles[3], vRules[3].second ) ) {
			fFlat( false );
			End( _DEC_WS_3F12A40F_No_large_region_repeats_one_nonzero_byte, MX_PG_ENTROPY );
		}
		if ( Begin( MX_C_ENTROPY, 5, ui8Profiles[4], vRules[4].second ) ) {
			fFlat( true );
			End( _DEC_WS_D6AA17B4_No_large_zero_filled_regions, MX_PG_ENTROPY );
		}

		if ( Begin( MX_C_ENTROPY, 6, ui8Profiles[5], vRules[5].second ) ) {
			for ( const auto & aR : vStats ) {
				if ( aR.ui8Kind == CPeEntropy::MX_RK_SECTION && aR.bStats && aR.ui64Size >= 0x10000 && aR.dMax - aR.dMin >= 5.0 ) {
					MX_RESULT & rRes = fRegion( MX_S_INFO, _DEC_WS_B3AE58A3_Entropy_changes_sharply_within_a_section, aR );
					rRes.wsExplanation = _DEC_WS_3634A5E9_The_section_mixes_very_regular_data_with_nearly_random_data__which_happens_when_compressed_or_encrypted_blobs_are_embedded_in_otherwise_ordinary_data_;
				}
			}
			End( _DEC_WS_6C86DDA6_Entropy_is_consistent_within_each_section, MX_PG_ENTROPY );
		}

		if ( Begin( MX_C_ENTROPY, 7, ui8Profiles[6], vRules[6].second ) ) {
			bool bAny = false;
			for ( const auto & aR : vStats ) {
				if ( aR.ui8Kind != CPeEntropy::MX_RK_TRAILING ) { continue; }
				bAny = true;
				if ( aR.bStats && aR.ui64Size >= 512 && aR.dEntropy >= 7.5 ) {
					MX_RESULT & rRes = fRegion( MX_S_INFO, _DEC_WS_8283CC8E_High_entropy_trailing_data, aR );
					rRes.wsExplanation = _DEC_WS_84942D15_Compressed_or_encrypted_data_is_appended_after_the_image___Installers_do_this_legitimately__droppers_do_it_to_carry_a_payload_;
				}
			}
			if ( !bAny ) { NotApplicable( _DEC_WS_2F5A3A58_The_file_has_no_trailing_data, MX_PG_ENTROPY ); }
			else { End( _DEC_WS_DC39E9F0_Trailing_data_does_not_have_high_entropy, MX_PG_ENTROPY ); }
		}

		if ( Begin( MX_C_ENTROPY, 8, ui8Profiles[7], vRules[7].second ) ) {
			for ( const auto & aR : vStats ) {
				if ( aR.ui8Kind == CPeEntropy::MX_RK_GAP && aR.bStats && aR.ui64Size >= 512 && aR.dEntropy > 3.0 ) {
					MX_RESULT & rRes = fRegion( MX_S_INFO, _DEC_WS_38BC7F02_Alignment_gap_contains_varied_data, aR );
					rRes.wsExplanation = _DEC_WS_AC7C8047_Gaps_between_structures_are_normally_zero_padding__varied_contents_suggest_hidden_data_;
				}
			}
			End( _DEC_WS_DD35E184_Alignment_gaps_contain_only_padding, MX_PG_ENTROPY );
		}
	}

	/**
	 * Checks .NET metadata and the Rich header.
	 **/
	void CPeValidation::CheckMetadata() {
		const CPeObject & poPe = (*m_ppoPe);
		{
			CPeDotNet dnNet;
			dnNet.Load( poPe );
			if ( Begin( MX_C_DOTNET, 1, MX_P_STRUCTURAL, _DEC_WS_0A61E127_CLI_header_and_metadata ) ) {
				if ( !dnNet.Present() ) { NotApplicable( _DEC_WS_624BDEB8_The_file_is_not_a__NET_assembly, MX_PG_DOTNET ); }
				else {
					if ( !dnNet.MetadataValid() ) {
						MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_C6D892D8_The__NET_metadata_could_not_be_decoded, MX_PG_DOTNET );
						rRes.wsField = _DEC_WS_90123B3D_IMAGE_COR20_HEADER;
						rRes.bOffset = true;
						rRes.ui64Offset = dnNet.Header().ui64Offset;
						rRes.ui64Length = 72;
						rRes.wsExplanation = _DEC_WS_CD8941F4_The_CLR_cannot_load_an_assembly_whose_metadata_root_or_tables_stream_is_invalid_;
						rRes.wsAction = _DEC_WS_4E324A2E_See_the_findings_on_the__NET_Inspector_page_;
					}
					End( _DEC_WS_A79ED502_The_CLI_header_and_metadata_were_decoded, MX_PG_DOTNET );
				}
			}
			if ( Begin( MX_C_DOTNET, 2, MX_P_RECOMMENDED, _DEC_WS_280D0DF5_Metadata_consistency ) ) {
				if ( !dnNet.Present() ) { NotApplicable( _DEC_WS_624BDEB8_The_file_is_not_a__NET_assembly, MX_PG_DOTNET ); }
				else {
					for ( const auto & aF : dnNet.Findings() ) {
						MX_RESULT & rRes = Add( aF.ui8Severity == CPeDotNet::MX_S_ERROR ? MX_S_ERROR : (aF.ui8Severity == CPeDotNet::MX_S_WARNING ? MX_S_WARNING : MX_S_INFO), aF.wsText, MX_PG_DOTNET );
						rRes.wsField = _DEC_WS_20999F68__NET_metadata;
						rRes.bOffset = true;
						rRes.ui64Offset = dnNet.MetadataSize() ? dnNet.MetadataOffset() : dnNet.Header().ui64Offset;
						rRes.ui64Length = dnNet.MetadataSize() ? 16 : 72;
						rRes.wsExplanation = aF.wsText;
					}
					End( _DEC_WS_47D53F6F_The__NET_metadata_is_consistent, MX_PG_DOTNET );
				}
			}
		}
		{
			CPeRichHeader rhRich;
			rhRich.Load( poPe );
			if ( Begin( MX_C_RICH, 1, MX_P_RECOMMENDED, _DEC_WS_BD16460F_Rich_header_checksum ) ) {
				if ( !rhRich.Present() ) { NotApplicable( _DEC_WS_35D52546_The_file_has_no_Rich_header, MX_PG_RICH ); }
				else {
					if ( !rhRich.ChecksumValid() ) {
						MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_1FF660AA_The_Rich_header_checksum_does_not_match, MX_PG_RICH );
						rRes.wsField = _DEC_WS_9B9DCD24_Rich_header_XOR_key;
						rRes.bOffset = true;
						rRes.ui64Offset = rhRich.RichOffset() + 4;
						rRes.ui64Length = 4;
						rRes.wsObserved = H8( rhRich.Key() );
						rRes.wsExpected = H8( rhRich.Checksum() );
						rRes.wsExplanation = _DEC_WS_91D6668D_The_DOS_header__DOS_stub__or_records_were_changed_after_linking__or_the_Rich_header_was_copied_from_another_file_to_disguise_the_build_environment_;
					}
					End( _DEC_WS_D9407A11_The_Rich_header_checksum_matches, MX_PG_RICH );
				}
			}
			if ( Begin( MX_C_RICH, 2, MX_P_STRICT, _DEC_WS_F0D3706F_Rich_header_consistency ) ) {
				if ( !rhRich.Present() ) { NotApplicable( _DEC_WS_35D52546_The_file_has_no_Rich_header, MX_PG_RICH ); }
				else {
					for ( const auto & aF : rhRich.Findings() ) {
						if ( aF.ui8Severity == CPeRichHeader::MX_S_ERROR ) { continue; }
						MX_RESULT & rRes = Add( aF.ui8Severity == CPeRichHeader::MX_S_WARNING ? MX_S_WARNING : MX_S_INFO, aF.wsText, MX_PG_RICH );
						rRes.wsField = _DEC_WS_104ACC22_Rich_header;
						rRes.bOffset = aF.bOffset;
						rRes.ui64Offset = aF.ui64Offset;
						rRes.ui64Length = 8;
						rRes.wsExplanation = aF.wsText;
					}
					End( _DEC_WS_24808C02_The_Rich_header_is_consistent, MX_PG_RICH );
				}
			}
		}
	}

}	// namespace mx
