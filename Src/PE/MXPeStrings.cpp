#include "MXPeStrings.h"

#include "../Files/MXFile.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeDebugInfo.h"
#include "MXPeObject.h"

#include <algorithm>
#include <chrono>

namespace mx {

	namespace {

		bool															IsAsciiPrintable( uint32_t _ui32C ) { return (_ui32C >= 0x20 && _ui32C < 0x7F) || _ui32C == 0x09 || _ui32C == 0x0A || _ui32C == 0x0D; }

		bool															IsLetter( wchar_t _wcC ) { return (_wcC >= L'A' && _wcC <= L'Z') || (_wcC >= L'a' && _wcC <= L'z'); }

		bool															IsDigit( wchar_t _wcC ) { return _wcC >= L'0' && _wcC <= L'9'; }

		bool															IsHexDigit( wchar_t _wcC ) { return IsDigit( _wcC ) || (_wcC >= L'A' && _wcC <= L'F') || (_wcC >= L'a' && _wcC <= L'f'); }

		bool															IsSpace( wchar_t _wcC ) { return _wcC == L' ' || _wcC == L'\t' || _wcC == L'\r' || _wcC == L'\n'; }

		wchar_t															Lower( wchar_t _wcC ) { return (_wcC >= L'A' && _wcC <= L'Z') ? wchar_t( _wcC + 32 ) : _wcC; }

		bool															StartsWithI( const wchar_t * _pwcText, size_t _sLen, const std::wstring &_wsPrefix ) {
			if ( _wsPrefix.size() > _sLen ) { return false; }
			for ( size_t I = 0; I < _wsPrefix.size(); ++I ) {
				if ( Lower( _pwcText[I] ) != _wsPrefix[I] ) { return false; }
			}
			return true;
		}

		bool															ContainsI( const wchar_t * _pwcText, size_t _sLen, const std::wstring &_wsNeedle ) {
			if ( _wsNeedle.size() > _sLen ) { return false; }
			for ( size_t I = 0; I + _wsNeedle.size() <= _sLen; ++I ) {
				if ( StartsWithI( _pwcText + I, _sLen - I, _wsNeedle ) ) { return true; }
			}
			return false;
		}

		bool															EndsWithI( const wchar_t * _pwcText, size_t _sLen, const std::wstring &_wsSuffix ) {
			if ( _wsSuffix.size() > _sLen ) { return false; }
			return StartsWithI( _pwcText + (_sLen - _wsSuffix.size()), _wsSuffix.size(), _wsSuffix );
		}

		struct MX_PATTERNS {
			std::wstring												wsWww;
			std::wstring												wsConv;
			std::vector<std::wstring>									vPathPrefixes;
			std::vector<std::wstring>									vUnixPrefixes;
			std::vector<std::wstring>									vExtensions;
			std::vector<std::wstring>									vRegPrefixes;
			std::vector<std::wstring>									vRegContains;
		};

		const MX_PATTERNS &												Patterns() {
			static const MX_PATTERNS s_pPatterns = []() {
				MX_PATTERNS pRet;
				const std::wstring wsB( 1, L'\\' );
				pRet.wsWww = _DEC_WS_3ABADB12_www_;
				pRet.wsConv = _DEC_WS_3C3D6E7F_diouxXeEfgGcCsSpaA;
				pRet.vPathPrefixes = { wsB + _DEC_WS_96274A7A_systemroot + wsB, wsB + _DEC_WS_092FB68E_device + wsB, wsB + _DEC_WS_AF6115FE___ + wsB };
				for ( const auto & aDir : { _DEC_WS_1762498C_usr, _DEC_WS_2EB55CC9_etc, _DEC_WS_AA275AED_bin, _DEC_WS_2CEF7D48_tmp, _DEC_WS_6DD08706_var, _DEC_WS_71D60CD0_home, _DEC_WS_2BD08434_proc, _DEC_WS_C49D99DC_opt } ) {
					pRet.vUnixPrefixes.push_back( std::wstring( 1, L'/' ) + aDir + std::wstring( 1, L'/' ) );
				}
				const std::wstring wsExt = _DEC_WS_90B7E8AD_c_cc_cpp_cxx_h_hpp_hxx_asm_rc_def_py_cs_vb_pas_go_rs_dll_exe_sys_drv_ocx_cpl_scr_pdb_lib_obj_bat_cmd_ps1_vbs_js_ini_inf_cfg_log_txt_dat_tmp_xml_json_manifest_mui_msi_cab_zip_lnk_efi_tlb_chm_hlp_db_ico_png_bmp_jpg_htm_html;
				std::wstring wsCur;
				for ( size_t I = 0; I <= wsExt.size(); ++I ) {
					if ( I == wsExt.size() || wsExt[I] == L' ' ) {
						if ( wsCur.size() ) { pRet.vExtensions.push_back( std::wstring( 1, L'.' ) + wsCur ); }
						wsCur.clear();
					}
					else { wsCur.push_back( wsExt[I] ); }
				}
				pRet.vRegPrefixes = { _DEC_WS_C8723C82_hkey_, _DEC_WS_611F1D7F_hklm + wsB, _DEC_WS_F5EB99E6_hkcu + wsB, _DEC_WS_6B8F0C45_hkcr + wsB, _DEC_WS_1FE37455_hku + wsB, _DEC_WS_013F2CB7_hkcc + wsB, wsB + _DEC_WS_CDA81D0A_registry + wsB };
				pRet.vRegContains = { _DEC_WS_77D068CF_software + wsB, _DEC_WS_24513753_currentcontrolset + wsB, wsB + _DEC_WS_41E6EE2E_currentversion + wsB, _DEC_WS_C94D118B_system + wsB + _DEC_WS_B2EB27E2_controlset };
				return pRet;
			}();
			return s_pPatterns;
		}

		bool															MatchGuid( const wchar_t * _pwcText, size_t _sLen ) {
			const size_t sGroups[5] = { 8, 4, 4, 4, 12 };
			for ( size_t I = 0; I + 36 <= _sLen; ++I ) {
				size_t sPos = I;
				bool bOk = true;
				for ( size_t G = 0; G < 5 && bOk; ++G ) {
					for ( size_t J = 0; J < sGroups[G] && bOk; ++J ) { bOk = IsHexDigit( _pwcText[sPos++] ); }
					if ( bOk && G < 4 ) { bOk = _pwcText[sPos++] == L'-'; }
				}
				if ( bOk && (I == 0 || !IsHexDigit( _pwcText[I-1] )) && (sPos == _sLen || !IsHexDigit( _pwcText[sPos] )) ) { return true; }
			}
			return false;
		}

		bool															ParseDottedQuad( const wchar_t * _pwcText, size_t _sLen, size_t _sStart, size_t &_sEnd, uint32_t _ui32Parts[4] ) {
			size_t sPos = _sStart;
			for ( size_t P = 0; P < 4; ++P ) {
				size_t sDigits = 0;
				uint32_t ui32V = 0;
				while ( sPos < _sLen && IsDigit( _pwcText[sPos] ) && sDigits < 4 ) {
					ui32V = ui32V * 10 + uint32_t( _pwcText[sPos] - L'0' );
					++sPos;
					++sDigits;
				}
				if ( !sDigits || sDigits > 3 || ui32V > 255 ) { return false; }
				_ui32Parts[P] = ui32V;
				if ( P < 3 ) {
					if ( sPos >= _sLen || _pwcText[sPos] != L'.' ) { return false; }
					++sPos;
				}
			}
			if ( sPos < _sLen && (IsDigit( _pwcText[sPos] ) || (_pwcText[sPos] == L'.' && sPos + 1 < _sLen && IsDigit( _pwcText[sPos+1] ))) ) { return false; }
			_sEnd = sPos;
			return true;
		}

		bool															MatchUrl( const wchar_t * _pwcText, size_t _sLen ) {
			if ( StartsWithI( _pwcText, _sLen, Patterns().wsWww ) && _sLen > 5 && IsLetter( _pwcText[4] ) ) { return true; }
			for ( size_t I = 2; I + 3 < _sLen; ++I ) {
				if ( _pwcText[I] != L':' || _pwcText[I+1] != L'/' || _pwcText[I+2] != L'/' ) { continue; }
				size_t sStart = I;
				while ( sStart > 0 && (IsLetter( _pwcText[sStart-1] ) || IsDigit( _pwcText[sStart-1] ) || _pwcText[sStart-1] == L'+' || _pwcText[sStart-1] == L'.' || _pwcText[sStart-1] == L'-') ) { --sStart; }
				if ( I - sStart >= 2 && I - sStart <= 16 && IsLetter( _pwcText[sStart] ) && I + 3 < _sLen && !IsSpace( _pwcText[I+3] ) ) { return true; }
			}
			return false;
		}

		bool															MatchEmail( const wchar_t * _pwcText, size_t _sLen ) {
			auto fLocal = []( wchar_t _wcC ) { return IsLetter( _wcC ) || IsDigit( _wcC ) || _wcC == L'.' || _wcC == L'_' || _wcC == L'%' || _wcC == L'+' || _wcC == L'-'; };
			auto fDomain = []( wchar_t _wcC ) { return IsLetter( _wcC ) || IsDigit( _wcC ) || _wcC == L'.' || _wcC == L'-'; };
			for ( size_t I = 1; I + 3 < _sLen; ++I ) {
				if ( _pwcText[I] != L'@' ) { continue; }
				size_t sL = I;
				while ( sL > 0 && fLocal( _pwcText[sL-1] ) ) { --sL; }
				if ( sL == I || (sL > 0 && (_pwcText[sL-1] == L'?' || _pwcText[sL-1] == L'@')) ) { continue; }
				size_t sR = I + 1;
				size_t sLastDot = SIZE_MAX;
				while ( sR < _sLen && fDomain( _pwcText[sR] ) ) {
					if ( _pwcText[sR] == L'.' ) { sLastDot = sR; }
					++sR;
				}
				if ( sR < _sLen && _pwcText[sR] == L'@' ) { continue; }
				if ( sLastDot == SIZE_MAX || sLastDot <= I + 1 ) { continue; }
				size_t sTld = 0;
				for ( size_t J = sLastDot + 1; J < sR; ++J ) {
					if ( !IsLetter( _pwcText[J] ) ) {
						sTld = 0;
						break;
					}
					++sTld;
				}
				if ( sTld >= 2 && sTld <= 12 ) { return true; }
			}
			return false;
		}

		bool															MatchFormat( const wchar_t * _pwcText, size_t _sLen ) {
			for ( size_t I = 0; I + 1 < _sLen; ++I ) {
				if ( _pwcText[I] == L'{' && I + 2 < _sLen && IsDigit( _pwcText[I+1] ) ) {
					size_t J = I + 1;
					while ( J < _sLen && IsDigit( _pwcText[J] ) ) { ++J; }
					if ( J < _sLen && (_pwcText[J] == L'}' || _pwcText[J] == L':' || _pwcText[J] == L',') ) { return true; }
				}
				if ( _pwcText[I] != L'%' ) { continue; }
				size_t J = I + 1;
				if ( _pwcText[J] == L'%' ) {
					++I;
					continue;
				}
				while ( J < _sLen && (_pwcText[J] == L'-' || _pwcText[J] == L'+' || _pwcText[J] == L' ' || _pwcText[J] == L'#' || _pwcText[J] == L'0') ) { ++J; }
				while ( J < _sLen && (IsDigit( _pwcText[J] ) || _pwcText[J] == L'*') ) { ++J; }
				if ( J < _sLen && _pwcText[J] == L'.' ) {
					++J;
					while ( J < _sLen && (IsDigit( _pwcText[J] ) || _pwcText[J] == L'*') ) { ++J; }
				}
				if ( J + 2 < _sLen && _pwcText[J] == L'I' && _pwcText[J+1] == L'6' && _pwcText[J+2] == L'4' ) { J += 3; }
				else {
					while ( J < _sLen && (_pwcText[J] == L'l' || _pwcText[J] == L'h' || _pwcText[J] == L'z' || _pwcText[J] == L'j' || _pwcText[J] == L't' || _pwcText[J] == L'L' || _pwcText[J] == L'w') ) { ++J; }
				}
				if ( J >= _sLen ) { continue; }
				const wchar_t wcConv = _pwcText[J];
				if ( Patterns().wsConv.find( wcConv ) == std::wstring::npos ) { continue; }
				if ( J + 1 < _sLen && IsLetter( _pwcText[J+1] ) && J == I + 1 ) { continue; }
				return true;
			}
			return false;
		}

		bool															MatchPath( const wchar_t * _pwcText, size_t _sLen ) {
			if ( _sLen >= 3 && IsLetter( _pwcText[0] ) && _pwcText[1] == L':' && (_pwcText[2] == L'\\' || _pwcText[2] == L'/') ) { return true; }
			if ( _sLen >= 3 && _pwcText[0] == L'\\' && _pwcText[1] == L'\\' && (IsLetter( _pwcText[2] ) || IsDigit( _pwcText[2] ) || _pwcText[2] == L'?' || _pwcText[2] == L'.') ) { return true; }
			if ( _sLen >= 4 && _pwcText[0] == L'%' ) {
				size_t J = 1;
				while ( J < _sLen && (IsLetter( _pwcText[J] ) || IsDigit( _pwcText[J] ) || _pwcText[J] == L'_' || _pwcText[J] == L'(' || _pwcText[J] == L')') ) { ++J; }
				if ( J > 1 && J + 1 < _sLen && _pwcText[J] == L'%' && (_pwcText[J+1] == L'\\' || _pwcText[J+1] == L'/') ) { return true; }
			}
			for ( auto & aPrefix : Patterns().vPathPrefixes ) {
				if ( StartsWithI( _pwcText, _sLen, aPrefix ) ) { return true; }
			}
			if ( _sLen >= 4 && _pwcText[0] == L'.' && (_pwcText[1] == L'/' || _pwcText[1] == L'\\' || (_pwcText[1] == L'.' && (_pwcText[2] == L'/' || _pwcText[2] == L'\\'))) ) { return true; }
			if ( _sLen >= 5 && _pwcText[0] == L'/' ) {
				for ( auto & aPrefix : Patterns().vUnixPrefixes ) {
					if ( StartsWithI( _pwcText, _sLen, aPrefix ) ) { return true; }
				}
			}
			bool bSpace = false;
			size_t sBack = 0;
			for ( size_t I = 0; I < _sLen; ++I ) {
				bSpace = bSpace || _pwcText[I] == L' ';
				sBack += _pwcText[I] == L'\\' ? 1 : 0;
			}
			size_t sDot = std::wstring::npos;
			for ( size_t I = _sLen; I-- > 0; ) {
				if ( _pwcText[I] == L'.' ) {
					sDot = I;
					break;
				}
				if ( _pwcText[I] == L'\\' || _pwcText[I] == L'/' || _pwcText[I] == L' ' ) { break; }
			}
			bool bExt = false;
			if ( sDot != std::wstring::npos && sDot > 0 ) {
				for ( auto & wsExt : Patterns().vExtensions ) {
					if ( _sLen - sDot == wsExt.size() && EndsWithI( _pwcText, _sLen, wsExt ) ) {
						bExt = true;
						break;
					}
				}
			}
			if ( bExt && (!bSpace || sBack) ) { return true; }
			size_t sSlash = 0;
			for ( size_t I = 0; I < _sLen; ++I ) { sSlash += _pwcText[I] == L'/' ? 1 : 0; }
			if ( !bSpace && sSlash >= 2 && sDot != std::wstring::npos && sDot + 1 < _sLen && IsLetter( _pwcText[sDot+1] ) && _sLen - sDot <= 6 ) { return true; }
			return sBack >= 2 && !bSpace && sDot != std::wstring::npos;
		}

		bool															MatchRegistry( const wchar_t * _pwcText, size_t _sLen ) {
			for ( auto & aPrefix : Patterns().vRegPrefixes ) {
				if ( StartsWithI( _pwcText, _sLen, aPrefix ) ) { return true; }
			}
			for ( auto & aPart : Patterns().vRegContains ) {
				if ( ContainsI( _pwcText, _sLen, aPart ) ) { return true; }
			}
			return false;
		}

		bool															MatchVersion( const wchar_t * _pwcText, size_t _sLen, bool &_bIpLike ) {
			_bIpLike = false;
			size_t sPos = (_sLen && (_pwcText[0] == L'v' || _pwcText[0] == L'V')) ? 1 : 0;
			size_t sParts = 0;
			uint32_t ui32First = 0;
			bool bAllSmall = true, bAllByte = true;
			bool bComma = false, bAllSame = true;
			uint32_t ui32Prev = 0;
			while ( sPos < _sLen ) {
				size_t sDigits = 0;
				uint32_t ui32V = 0;
				while ( sPos < _sLen && IsDigit( _pwcText[sPos] ) ) {
					if ( ui32V < 1000000 ) { ui32V = ui32V * 10 + uint32_t( _pwcText[sPos] - L'0' ); }
					++sPos;
					++sDigits;
				}
				if ( !sDigits || sDigits > 6 ) { return false; }
				if ( !sParts ) { ui32First = ui32V; }
				else if ( ui32V != ui32Prev ) { bAllSame = false; }
				ui32Prev = ui32V;
				bAllSmall = bAllSmall && ui32V < 10;
				bAllByte = bAllByte && ui32V <= 255;
				++sParts;
				if ( sPos == _sLen ) { break; }
				if ( _pwcText[sPos] == L'.' ) { ++sPos; }
				else if ( _pwcText[sPos] == L',' ) {
					bComma = true;
					++sPos;
					while ( sPos < _sLen && _pwcText[sPos] == L' ' ) { ++sPos; }
				}
				else { return false; }
			}
			if ( sParts < 2 || sParts > 4 ) { return false; }
			_bIpLike = !bComma && sParts == 4 && bAllByte && !bAllSmall && (ui32First >= 10 || bAllSame);
			return true;
		}

		const uint32_t													g_ui32Bigrams[26] = { 0x1FEFDFF, 0x136DB17, 0x13EFDFF, 0x1FEFB7F, 0x1FFFDFF, 0x15EF97D, 0x07EF9DF, 0x11E5919, 0x2BFFD7F, 0x0144011, 0x01C6971, 0x17EFD7F, 0x13EFD7F,
			0x13EFDFF, 0x0FEFDFF, 0x17EDDFF, 0x0100800, 0x17EFD7F, 0x17FFDFF, 0x1FEFDFF, 0x08EF9FF, 0x00CD93F, 0x006E191, 0x088C115, 0x04CF911, 0x0000111 };

		uint32_t														Script( wchar_t _wcC ) {
			if ( _wcC < 0x80 ) { return 0; }
			if ( _wcC < 0x250 ) { return 1; }
			if ( _wcC >= 0x370 && _wcC < 0x400 ) { return 2; }
			if ( _wcC >= 0x400 && _wcC < 0x530 ) { return 3; }
			if ( _wcC >= 0x590 && _wcC < 0x600 ) { return 4; }
			if ( _wcC >= 0x600 && _wcC < 0x700 ) { return 5; }
			if ( _wcC >= 0x2000 && _wcC < 0x2200 ) { return 6; }
			if ( (_wcC >= 0x3000 && _wcC < 0xA000) || (_wcC >= 0xFF00 && _wcC < 0xFFF0) ) { return 7; }
			if ( _wcC >= 0xAC00 && _wcC < 0xD7B0 ) { return 8; }
			if ( _wcC >= 0xD800 && _wcC < 0xE000 ) { return 9; }
			return 10 + (uint32_t( _wcC ) >> 8);
		}

		uint8_t															Quality( const wchar_t * _pwcText, size_t _sLen ) {
			if ( !_sLen ) { return 0; }
			size_t sLetters = 0, sDigits = 0, sSpaces = 0, sPunct = 0, sOther = 0, sControls = 0, sMaxRun = 1, sRun = 1, sLatinExt = 0, sDollar = 0;
			wchar_t wcDistinct[3] = {};
			size_t sDistinct = 0;
			uint32_t ui32Script = 0;
			bool bMixedScripts = false;
			for ( size_t I = 0; I < _sLen; ++I ) {
				const wchar_t wcC = _pwcText[I];
				if ( IsLetter( wcC ) ) { ++sLetters; }
				else if ( IsDigit( wcC ) ) { ++sDigits; }
				else if ( wcC == L' ' || wcC == L'_' ) { ++sSpaces; }
				else if ( wcC == L'\t' || wcC == L'\r' || wcC == L'\n' ) { ++sControls; }
				else if ( wcC == L':' && ((I + 1 < _sLen && _pwcText[I+1] == L':') || (I && _pwcText[I-1] == L':')) ) { ++sSpaces; }
				else if ( wcC < 0x80 || (wcC >= 0xA0 && wcC < 0xC0) || wcC == 0xD7 || wcC == 0xF7 ) {
					++sPunct;
					sDollar += wcC == L'$' ? 1 : 0;
				}
				else {
					++sOther;
					sLatinExt += (wcC >= 0x100 && wcC < 0x250) ? 1 : 0;
					const uint32_t ui32S = Script( wcC );
					if ( ui32S != 6 ) {
						if ( ui32Script && ui32Script != ui32S ) { bMixedScripts = true; }
						ui32Script = ui32S;
					}
				}
				if ( sDistinct < 3 && wcC != L' ' && std::find( wcDistinct, wcDistinct + sDistinct, wcC ) == wcDistinct + sDistinct ) { wcDistinct[sDistinct++] = wcC; }
				if ( I ) {
					sRun = wcC == _pwcText[I-1] ? sRun + 1 : 1;
					sMaxRun = std::max( sMaxRun, sRun );
				}
			}
			if ( !sLetters && !sDigits && !sOther ) { return 0; }
			double dScore = 100.0;
			const size_t sVisible = _sLen - sSpaces - sControls;
			if ( sControls ) { dScore -= _sLen < 12 ? 45.0 : std::min<double>( double( sControls ) * 8.0, 30.0 ); }
			if ( sVisible && sPunct * 4 > sVisible ) { dScore -= sPunct * 5 > sVisible * 2 ? 60.0 : 30.0; }
			if ( _sLen >= 4 && sMaxRun * 2 > _sLen ) { dScore -= 45.0; }
			if ( _sLen >= 4 && sDistinct <= 2 && sDigits < _sLen ) { dScore -= 50.0; }
			if ( sLatinExt * 2 > sVisible ) { dScore -= 50.0; }
			if ( sDollar && _sLen < 12 ) { dScore -= 30.0; }
			for ( size_t I = 1; I + 2 < _sLen; ++I ) {
				if ( _pwcText[I] == L'_' && _pwcText[I+1] == L'_' && _pwcText[I+2] == L'_' ) {
					dScore -= 30.0;
					break;
				}
			}
			if ( sOther ) {
				if ( bMixedScripts ) { dScore -= 50.0; }
				if ( ui32Script > 1 && ui32Script != 6 && sLetters && sOther < 3 ) { dScore -= 40.0; }
				if ( sOther == 1 && _sLen <= 8 ) { dScore -= 40.0; }
				if ( ui32Script == 9 ) { dScore -= 50.0; }
				if ( ui32Script == 1 && _sLen <= 8 && sOther >= 2 ) { dScore -= 45.0; }
				if ( ui32Script == 1 && sOther * 2 > sLetters ) { dScore -= 40.0; }
				if ( ui32Script > 1 && ui32Script != 6 && sDigits && sOther < 4 ) { dScore -= 40.0; }
			}
			size_t sAPush = 0, sDollarCode = 0;
			for ( size_t I = 0; I + 1 < _sLen; ++I ) {
				const wchar_t wcN = _pwcText[I+1];
				if ( _pwcText[I] == L'A' && (wcN == L'T' || wcN == L'U' || wcN == L'V' || wcN == L'W') ) { ++sAPush; }
				if ( wcN == L'$' && I + 2 < _sLen && (_pwcText[I+2] == L' ' || _pwcText[I+2] == L'H') && _pwcText[I] != L' ' ) { ++sDollarCode; }
			}
			if ( sAPush >= 2 ) { dScore -= 50.0; }
			if ( sDollarCode ) { dScore -= 50.0; }
			if ( sLetters >= 3 ) {
				size_t sGood = 0, sCounted = 0;
				for ( size_t I = 0; I < _sLen; ) {
					if ( !IsLetter( _pwcText[I] ) ) {
						++I;
						continue;
					}
					size_t J = I, sV = 0, sFlips = 0, sUp = 0, sRare = 0;
					while ( J < _sLen && IsLetter( _pwcText[J] ) ) {
						const wchar_t wcL = Lower( _pwcText[J] );
						if ( J > I ) {
							const uint32_t ui32A = uint32_t( Lower( _pwcText[J-1] ) - L'a' ), ui32B = uint32_t( wcL - L'a' );
							sRare += (g_ui32Bigrams[ui32A] & (1U << ui32B)) ? 0 : 1;
						}
						sV += (wcL == L'a' || wcL == L'e' || wcL == L'i' || wcL == L'o' || wcL == L'u' || wcL == L'y') ? 1 : 0;
						sUp += (_pwcText[J] >= L'A' && _pwcText[J] <= L'Z') ? 1 : 0;
						if ( J > I && _pwcText[J-1] >= L'a' && _pwcText[J-1] <= L'z' && _pwcText[J] >= L'A' && _pwcText[J] <= L'Z' ) { ++sFlips; }
						++J;
					}
					const size_t sWord = J - I;
					if ( sWord >= 3 ) {
						sCounted += sWord;
						const double dV = double( sV ) / double( sWord );
						const bool bAllCaps = sUp == sWord;

						const bool bCase = sFlips * 3 <= sWord && !(sUp > 1 && sUp < sWord && _pwcText[I] >= L'a' && _pwcText[I] <= L'z' && sFlips == 0);
						const bool bNormalCase = sUp == 0 || (sUp == 1 && _pwcText[I] >= L'A' && _pwcText[I] <= L'Z');
						const bool bVowels = bAllCaps ? (sWord <= 5 || (dV >= 0.15 && dV <= 0.8)) : (sV && dV >= (bNormalCase ? 0.1 : 0.18) && dV <= 0.8);
						bool bBigrams = sWord <= 3 ? sRare == 0 : (sWord <= 7 ? sRare <= 1 : !(sRare >= 2 && sRare * 6 >= sWord - 1));
						if ( !bBigrams && bNormalCase && sWord >= 4 ) { bBigrams = sRare * 2 <= sWord - 1; }
						if ( bVowels && bCase && bBigrams ) { sGood += sWord; }
					}
					I = J;
				}
				if ( !sCounted ) { dScore -= 25.0; }
				else if ( sGood * 2 < sCounted ) { dScore -= 45.0; }
			}
			else if ( !sOther ) { dScore -= 30.0; }
			if ( sLetters + sOther < 3 ) { dScore -= 30.0; }
			if ( _sLen <= 6 ) {
				if ( sSpaces > 1 || (sSpaces && _pwcText[0] != L'_') ) { dScore -= 25.0; }
				if ( sPunct ) { dScore -= 20.0; }
				if ( sLetters < 4 && !sOther ) { dScore -= 20.0; }
			}
			return uint8_t( std::clamp( dScore, 0.0, 100.0 ) );
		}

		struct MX_SCANNER {
			const CPeStrings::MX_OPTIONS &								oOptions;
			const CPeStrings::MX_LAYOUT &								lLayout;
			CPeStrings::MX_RESULT &										rResult;
			bool														bStop = false;
			size_t														sSectionHint = 0;

			struct MX_RUN8 {
				bool													bIn = false;
				uint64_t												ui64Start = 0;
				uint32_t												ui32Chars = 0;
				bool													bMulti = false;
				std::wstring											wsText;
				uint32_t												ui32Pending = 0;
				uint32_t												ui32SeqLen = 0;
				uint32_t												ui32Cp = 0;
				uint64_t												ui64SeqStart = 0;
			}															r8;

			struct MX_RUN16 {
				bool													bIn = false;
				uint64_t												ui64Start = 0;
				uint32_t												ui32Chars = 0;
				bool													bAsciiPairs = true;
				std::wstring											wsText;
				bool													bHaveLow = false;
				uint8_t													ui8Low = 0;
			}															r16[2];

			void														Append( std::wstring &_wsText, uint32_t _ui32Cp ) {
				if ( _wsText.size() >= CPeStrings::MX_MAX_STORED_CHARS ) { return; }
				if ( _ui32Cp > 0xFFFF ) {
					_ui32Cp -= 0x10000;
					_wsText.push_back( wchar_t( 0xD800 + (_ui32Cp >> 10) ) );
					_wsText.push_back( wchar_t( 0xDC00 + (_ui32Cp & 0x3FF) ) );
				}
				else { _wsText.push_back( wchar_t( _ui32Cp ) ); }
			}

			uint16_t													Location( uint64_t _ui64Offset ) {
				if ( _ui64Offset < lLayout.ui64HeaderEnd ) { return CPeStrings::MX_L_HEADERS; }
				if ( _ui64Offset >= lLayout.ui64OverlayStart ) { return CPeStrings::MX_L_OVERLAY; }
				const auto & vSect = lLayout.vSections;
				if ( sSectionHint < vSect.size() && _ui64Offset >= vSect[sSectionHint].ui64RawStart && _ui64Offset < vSect[sSectionHint].ui64RawEnd ) { return uint16_t( sSectionHint ); }
				for ( size_t I = 0; I < vSect.size() && I < CPeStrings::MX_L_HEADERS; ++I ) {
					if ( _ui64Offset >= vSect[I].ui64RawStart && _ui64Offset < vSect[I].ui64RawEnd ) {
						sSectionHint = I;
						return uint16_t( I );
					}
				}
				return CPeStrings::MX_L_UNMAPPED;
			}

			void														Emit( uint8_t _ui8Encoding, uint64_t _ui64Offset, uint64_t _ui64Bytes, uint32_t _ui32Chars, const std::wstring &_wsText, bool _bTerminated ) {
				if ( bStop ) { return; }
				if ( rResult.vStrings.size() >= CPeStrings::MX_MAX_STRINGS || rResult.vText.size() + _wsText.size() > CPeStrings::MX_MAX_TEXT_POOL ) {
					rResult.bLimit = true;
					bStop = true;
					return;
				}
				CPeStrings::MX_STRING sString;
				sString.ui64Offset = _ui64Offset;
				sString.ui32Bytes = uint32_t( std::min<uint64_t>( _ui64Bytes, 0xFFFFFFFFULL ) );
				sString.ui32Chars = _ui32Chars;
				sString.ui32TextStart = uint32_t( rResult.vText.size() );
				sString.ui32TextLen = uint32_t( _wsText.size() );
				sString.ui8Encoding = _ui8Encoding;
				sString.ui16Location = Location( _ui64Offset );
				if ( _bTerminated ) { sString.ui8Flags |= CPeStrings::MX_SF_TERMINATED; }
				if ( _wsText.size() < _ui32Chars && !(_ui32Chars > _wsText.size() && _wsText.size() == _ui32Chars) ) {
					size_t sUnits = 0;
					for ( wchar_t wcC : _wsText ) { sUnits += (wcC >= 0xDC00 && wcC <= 0xDFFF) ? 0 : 1; }
					if ( sUnits < _ui32Chars ) { sString.ui8Flags |= CPeStrings::MX_SF_TRUNCATED; }
				}
				size_t sB = 0, sE = _wsText.size();
				while ( sB < sE && IsSpace( _wsText[sB] ) ) { ++sB; }
				while ( sE > sB && IsSpace( _wsText[sE-1] ) ) { --sE; }
				uint8_t ui8Quality = 0;
				sString.ui8Category = CPeStrings::Classify( _wsText.data() + sB, sE - sB, ui8Quality );
				sString.ui8Quality = ui8Quality;
				const uint8_t ui8Cat = sString.ui8Category;
				const bool bStructured = CPeStrings::IsInteresting( ui8Cat ) || ui8Cat == CPeStrings::MX_C_VERSION || ui8Cat == CPeStrings::MX_C_HEX;
				if ( !bStructured && sString.ui16Location < lLayout.vCode.size() && lLayout.vCode[sString.ui16Location] ) {
					const size_t sTrim = sE - sB;
					const uint8_t ui8Penalty = sTrim <= 7 ? 45 : (sTrim <= 10 ? 20 : 0);
					ui8Quality = uint8_t( ui8Quality > ui8Penalty ? ui8Quality - ui8Penalty : 0 );
					sString.ui8Quality = ui8Quality;
				}
				if ( ui8Quality < CPeStrings::MX_NOISE_THRESHOLD ) { sString.ui8Flags |= CPeStrings::MX_SF_NOISE; }
				else if ( CPeStrings::IsInteresting( sString.ui8Category ) ) { sString.ui8Flags |= CPeStrings::MX_SF_INTERESTING; }
				const auto & vKnown = lLayout.vKnown;
				auto aIt = std::lower_bound( vKnown.begin(), vKnown.end(), _ui64Offset, []( const CPeStrings::MX_KNOWN &_kK, uint64_t _ui64V ) { return _kK.ui64Offset < _ui64V; } );
				if ( aIt != vKnown.end() && aIt->ui64Offset == _ui64Offset && _ui8Encoding != CPeStrings::MX_E_UTF16 ) {
					sString.ui8Origin = aIt->ui8Origin;
					sString.ui32OriginIndex = aIt->ui32Index;
					sString.ui8Flags &= uint8_t( ~CPeStrings::MX_SF_NOISE );
					sString.ui8Quality = std::max<uint8_t>( sString.ui8Quality, 90 );
				}
				else {
					for ( auto & aRegion : lLayout.vRegions ) {
						if ( _ui64Offset >= aRegion.ui64Start && _ui64Offset < aRegion.ui64End ) {
							sString.ui8Origin = aRegion.ui8Origin;
							break;
						}
					}
					if ( sString.ui8Origin == CPeStrings::MX_O_NONE && sString.ui16Location == CPeStrings::MX_L_HEADERS ) { sString.ui8Origin = CPeStrings::MX_O_HEADERS; }
				}
				rResult.vText.insert( rResult.vText.end(), _wsText.begin(), _wsText.end() );
				rResult.vStrings.push_back( sString );
			}

			void														End8( uint64_t _ui64End, bool _bTerminated ) {
				if ( r8.bIn && !r8.bMulti && oOptions.bAscii ) {
					const auto & vKnown = lLayout.vKnown;
					auto aIt = std::upper_bound( vKnown.begin(), vKnown.end(), r8.ui64Start, []( uint64_t _ui64V, const CPeStrings::MX_KNOWN &_kK ) { return _ui64V < _kK.ui64Offset; } );
					while ( aIt != vKnown.end() && aIt->ui64Offset < _ui64End ) {
						const uint64_t ui64Split = aIt->ui64Offset;
						const size_t sCut = size_t( ui64Split - r8.ui64Start );
						const uint32_t ui32Prefix = uint32_t( sCut );
						if ( ui32Prefix >= oOptions.ui32MinLength ) {
							Emit( CPeStrings::MX_E_ASCII, r8.ui64Start, sCut, ui32Prefix, r8.wsText.substr( 0, std::min( sCut, r8.wsText.size() ) ), false );
						}
						r8.wsText.erase( 0, std::min( sCut, r8.wsText.size() ) );
						r8.ui32Chars -= ui32Prefix;
						r8.ui64Start = ui64Split;
						++aIt;
					}
				}
				if ( r8.bIn && r8.ui32Chars >= oOptions.ui32MinLength ) {
					const uint8_t ui8Enc = r8.bMulti ? CPeStrings::MX_E_UTF8 : CPeStrings::MX_E_ASCII;
					if ( (ui8Enc == CPeStrings::MX_E_ASCII && oOptions.bAscii) || (ui8Enc == CPeStrings::MX_E_UTF8 && oOptions.bUtf8) ) {
						Emit( ui8Enc, r8.ui64Start, _ui64End - r8.ui64Start, r8.ui32Chars, r8.wsText, _bTerminated );
					}
				}
				r8.bIn = false;
				r8.ui32Chars = 0;
				r8.bMulti = false;
				r8.wsText.clear();
				r8.ui32Pending = 0;
			}

			void														Feed8( uint8_t _ui8B, uint64_t _ui64Off ) {
				if ( r8.ui32Pending ) {
					if ( (_ui8B & 0xC0) == 0x80 ) {
						r8.ui32Cp = (r8.ui32Cp << 6) | (_ui8B & 0x3F);
						if ( --r8.ui32Pending ) { return; }
						const uint32_t ui32Min = r8.ui32SeqLen == 2 ? 0x80 : (r8.ui32SeqLen == 3 ? 0x800 : 0x10000);
						const uint32_t ui32Cp = r8.ui32Cp;
						const bool bOk = ui32Cp >= ui32Min && ui32Cp <= 0x10FFFF && !(ui32Cp >= 0xD800 && ui32Cp <= 0xDFFF) && ui32Cp >= 0xA0 && ui32Cp != 0xAD &&
							!(ui32Cp >= 0x2028 && ui32Cp <= 0x202E) && !(ui32Cp >= 0xFFF0 && ui32Cp <= 0xFFFF) && !(ui32Cp >= 0xE000 && ui32Cp <= 0xF8FF);
						if ( bOk ) {
							if ( !r8.bIn ) {
								r8.bIn = true;
								r8.ui64Start = r8.ui64SeqStart;
							}
							Append( r8.wsText, ui32Cp );
							++r8.ui32Chars;
							r8.bMulti = true;
						}
						else { End8( r8.ui64SeqStart, false ); }
						return;
					}
					r8.ui32Pending = 0;
					End8( r8.ui64SeqStart, false );
				}
				if ( IsAsciiPrintable( _ui8B ) ) {
					if ( !r8.bIn ) {
						r8.bIn = true;
						r8.ui64Start = _ui64Off;
					}
					Append( r8.wsText, _ui8B );
					++r8.ui32Chars;
					return;
				}
				if ( oOptions.bUtf8 && _ui8B >= 0xC2 && _ui8B <= 0xF4 ) {
					r8.ui64SeqStart = _ui64Off;
					if ( _ui8B >= 0xF0 ) {
						r8.ui32SeqLen = 4;
						r8.ui32Cp = _ui8B & 0x07;
					}
					else if ( _ui8B >= 0xE0 ) {
						r8.ui32SeqLen = 3;
						r8.ui32Cp = _ui8B & 0x0F;
					}
					else {
						r8.ui32SeqLen = 2;
						r8.ui32Cp = _ui8B & 0x1F;
					}
					r8.ui32Pending = r8.ui32SeqLen - 1;
					return;
				}
				End8( _ui64Off, _ui8B == 0 );
			}

			void														End16( MX_RUN16 &_rRun, bool _bTerminated ) {
				if ( _rRun.bIn && _rRun.ui32Chars >= oOptions.ui32MinLength && oOptions.bUtf16 && !(oOptions.bWideCjk && _rRun.bAsciiPairs) ) {
					Emit( CPeStrings::MX_E_UTF16, _rRun.ui64Start, uint64_t( _rRun.ui32Chars ) * 2, _rRun.ui32Chars, _rRun.wsText, _bTerminated );
				}
				_rRun.bIn = false;
				_rRun.ui32Chars = 0;
				_rRun.bAsciiPairs = true;
				_rRun.wsText.clear();
			}

			void														Feed16( MX_RUN16 &_rRun, uint16_t _ui16Unit, uint64_t _ui64Off ) {
				if ( CPeStrings::Utf16Accepted( _ui16Unit, oOptions.bWideCjk ) ) {
					if ( !_rRun.bIn ) {
						_rRun.bIn = true;
						_rRun.ui64Start = _ui64Off;
					}
					const uint8_t ui8Lo = uint8_t( _ui16Unit ), ui8Hi = uint8_t( _ui16Unit >> 8 );
					_rRun.bAsciiPairs = _rRun.bAsciiPairs && ui8Lo >= 0x20 && ui8Lo < 0x7F && ui8Hi >= 0x20 && ui8Hi < 0x7F;
					Append( _rRun.wsText, _ui16Unit );
					++_rRun.ui32Chars;
					return;
				}
				End16( _rRun, _ui16Unit == 0 );
			}

			void														Feed( uint8_t _ui8B, uint64_t _ui64Off ) {
				if ( oOptions.bAscii || oOptions.bUtf8 ) { Feed8( _ui8B, _ui64Off ); }
				if ( oOptions.bUtf16 ) {
					MX_RUN16 & rHi = r16[(_ui64Off + 1) & 1];
					if ( rHi.bHaveLow ) {
						rHi.bHaveLow = false;
						Feed16( rHi, uint16_t( rHi.ui8Low | (uint16_t( _ui8B ) << 8) ), _ui64Off - 1 );
					}
					MX_RUN16 & rLo = r16[_ui64Off & 1];
					rLo.ui8Low = _ui8B;
					rLo.bHaveLow = true;
				}
			}

			void														Finish( uint64_t _ui64End ) {
				if ( r8.ui32Pending ) { End8( r8.ui64SeqStart, false ); }
				else { End8( _ui64End, false ); }
				End16( r16[0], false );
				End16( r16[1], false );
			}
		};

	}

	// == Functions.
	/**
	 * Builds the layout of a PE file.
	 *
	 * \param _poPe The PE file.
	 * \return Returns the layout.
	 **/
	CPeStrings::MX_LAYOUT CPeStrings::BuildLayout( const CPeObject &_poPe ) {
		MX_LAYOUT lRet;
		lRet.ui64FileSize = _poPe.FileSize();
		const auto & vSections = _poPe.Sections();
		uint64_t ui64Headers = _poPe.SizeOfHeaders();
		const uint64_t ui64Table = uint64_t( _poPe.SectionsOffset() ) + uint64_t( vSections.size() ) * 40;
		if ( !ui64Headers || ui64Headers < ui64Table ) { ui64Headers = std::max<uint64_t>( ui64Headers, ui64Table ); }
		uint64_t ui64FirstRaw = lRet.ui64FileSize;
		for ( auto & aSect : vSections ) {
			if ( aSect.SizeOfRawData && aSect.PointerToRawData ) { ui64FirstRaw = std::min<uint64_t>( ui64FirstRaw, aSect.PointerToRawData ); }
		}
		lRet.ui64HeaderEnd = std::min( std::min( ui64Headers, ui64FirstRaw ), lRet.ui64FileSize );
		lRet.ui64OverlayStart = (_poPe.OverlaySize() && _poPe.OverlayOffset() < lRet.ui64FileSize) ? _poPe.OverlayOffset() : lRet.ui64FileSize;
		for ( auto & aSect : vSections ) {
			MX_SECTION_RANGE srRange;
			srRange.ui64RawStart = std::min<uint64_t>( aSect.PointerToRawData, lRet.ui64FileSize );
			srRange.ui64RawEnd = std::min<uint64_t>( uint64_t( aSect.PointerToRawData ) + aSect.SizeOfRawData, lRet.ui64FileSize );
			lRet.vSections.push_back( srRange );
			lRet.vCode.push_back( (aSect.Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) != 0 );
		}
		auto fKnown = [&]( uint64_t _ui64Rva, uint8_t _ui8Origin, uint32_t _ui32Index ) {
			uint64_t ui64Off = 0;
			if ( !_ui64Rva || !_poPe.RvaToFileOffset( _ui64Rva, ui64Off ) ) { return; }
			MX_KNOWN kKnown;
			kKnown.ui64Offset = ui64Off;
			kKnown.ui8Origin = _ui8Origin;
			kKnown.ui32Index = _ui32Index;
			lRet.vKnown.push_back( kKnown );
		};
		for ( size_t I = 0; I < _poPe.ImportModules().size(); ++I ) { fKnown( _poPe.ImportModules()[I].ui32NameRva, MX_O_IMPORT_MODULE, uint32_t( I ) ); }
		for ( size_t I = 0; I < _poPe.ImportFunctions().size(); ++I ) {
			const auto & aFunc = _poPe.ImportFunctions()[I];
			if ( !aFunc.bByOrdinal && aFunc.ui64HintNameRva ) { fKnown( aFunc.ui64HintNameRva + 2, MX_O_IMPORT_NAME, uint32_t( I ) ); }
		}
		for ( auto & aName : _poPe.ExportNames() ) { fKnown( aName.ui32NameRva, MX_O_EXPORT_NAME, aName.ui16EatIndex ); }
		if ( _poPe.ExportDescriptor() ) { fKnown( _poPe.ExportDescriptor()->Name, MX_O_EXPORT_MODULE, 0 ); }
		for ( size_t I = 0; I < vSections.size(); ++I ) {
			MX_KNOWN kKnown;
			kKnown.ui64Offset = uint64_t( _poPe.SectionsOffset() ) + uint64_t( I ) * 40;
			kKnown.ui8Origin = MX_O_SECTION_NAME;
			kKnown.ui32Index = uint32_t( I );
			if ( kKnown.ui64Offset < lRet.ui64FileSize ) { lRet.vKnown.push_back( kKnown ); }
		}
		try {
			CPeDebugInfo diDebug;
			diDebug.Load( _poPe );
			for ( auto & aEntry : diDebug.Entries() ) {
				if ( aEntry.iddDir.Type != CPeDebugInfo::MX_DT_CODEVIEW || !aEntry.bPayloadFile ) { continue; }
				uint64_t ui64Path = 0;
				if ( aEntry.cvCodeView.ui32Format == CPeDebugInfo::MX_CV_RSDS ) { ui64Path = 24; }
				else if ( aEntry.cvCodeView.ui32Format == CPeDebugInfo::MX_CV_NB10 ) { ui64Path = 16; }
				else { continue; }
				if ( aEntry.iddDir.SizeOfData ) {
					MX_REGION rRegion;
					rRegion.ui64Start = aEntry.ui64PayloadOffset;
					rRegion.ui64End = std::min<uint64_t>( aEntry.ui64PayloadOffset + aEntry.iddDir.SizeOfData, lRet.ui64FileSize );
					rRegion.ui8Origin = MX_O_DEBUG;
					lRet.vRegions.push_back( rRegion );
				}
				MX_KNOWN kKnown;
				kKnown.ui64Offset = aEntry.ui64PayloadOffset + ui64Path;
				kKnown.ui8Origin = MX_O_PDB_PATH;
				kKnown.ui32Index = aEntry.ui32Index;
				lRet.vKnown.push_back( kKnown );
			}
		}
		catch ( ... ) {}
		std::sort( lRet.vKnown.begin(), lRet.vKnown.end(), []( const MX_KNOWN &_kA, const MX_KNOWN &_kB ) { return _kA.ui64Offset < _kB.ui64Offset; } );
		lRet.vKnown.erase( std::unique( lRet.vKnown.begin(), lRet.vKnown.end(), []( const MX_KNOWN &_kA, const MX_KNOWN &_kB ) { return _kA.ui64Offset == _kB.ui64Offset; } ), lRet.vKnown.end() );

		const auto & vDirs = _poPe.DataDirectory();
		auto fRegion = [&]( uint64_t _ui64Rva, uint64_t _ui64Size, uint8_t _ui8Origin ) {
			uint64_t ui64Off = 0;
			if ( !_ui64Rva || !_ui64Size || !_poPe.RvaToFileOffset( _ui64Rva, ui64Off ) ) { return; }
			MX_REGION rRegion;
			rRegion.ui64Start = ui64Off;
			rRegion.ui64End = std::min( ui64Off + _ui64Size, lRet.ui64FileSize );
			rRegion.ui8Origin = _ui8Origin;
			lRet.vRegions.push_back( rRegion );
		};
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_RESOURCE ) { fRegion( vDirs[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress, vDirs[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].Size, MX_O_RESOURCES ); }
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_DEBUG ) { fRegion( vDirs[MX_IMAGE_DIRECTORY_ENTRY_DEBUG].VirtualAddress, vDirs[MX_IMAGE_DIRECTORY_ENTRY_DEBUG].Size, MX_O_DEBUG ); }
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR && vDirs[MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress ) {
			uint8_t ui8Cor[16] = {};
			if ( _poPe.ReadRelocBytes( vDirs[MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress, ui8Cor, sizeof( ui8Cor ) ) == sizeof( ui8Cor ) ) {
				const uint32_t ui32MetaRva = uint32_t( ui8Cor[8] ) | (uint32_t( ui8Cor[9] ) << 8) | (uint32_t( ui8Cor[10] ) << 16) | (uint32_t( ui8Cor[11] ) << 24);
				const uint32_t ui32MetaSize = uint32_t( ui8Cor[12] ) | (uint32_t( ui8Cor[13] ) << 8) | (uint32_t( ui8Cor[14] ) << 16) | (uint32_t( ui8Cor[15] ) << 24);
				fRegion( ui32MetaRva, ui32MetaSize, MX_O_CLR );
			}
		}
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			const uint64_t ui64Off = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
			const uint64_t ui64Size = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size;
			if ( ui64Off && ui64Size && ui64Off < lRet.ui64FileSize ) {
				MX_REGION rRegion;
				rRegion.ui64Start = ui64Off;
				rRegion.ui64End = std::min( ui64Off + ui64Size, lRet.ui64FileSize );
				rRegion.ui8Origin = MX_O_CERTIFICATE;
				lRet.vRegions.push_back( rRegion );
			}
		}
		return lRet;
	}

	/**
	 * Scans a file for strings.
	 *
	 * \param _wsPath The file.
	 * \param _oOptions The options.
	 * \param _lLayout The layout of the file.
	 * \param _abCancel Set by another thread to stop the scan.
	 * \param _aui64Progress Receives the number of bytes scanned so far.
	 * \param _rResult Receives the strings.
	 * \return Returns true if the file was scanned (completely or up to a limit).
	 **/
	bool CPeStrings::Scan( const std::wstring &_wsPath, const MX_OPTIONS &_oOptions, const MX_LAYOUT &_lLayout, const std::atomic<bool> &_abCancel,
		std::atomic<uint64_t> &_aui64Progress, MX_RESULT &_rResult ) {
		const auto aStart = std::chrono::steady_clock::now();
		_rResult = MX_RESULT();
		_rResult.oOptions = _oOptions;
		_rResult.oOptions.ui32MinLength = std::clamp<uint32_t>( _oOptions.ui32MinLength, 3, 256 );
		CFile fFile;
		if ( _wsPath.empty() || !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) { return false; }
		MX_SCANNER sScanner { _rResult.oOptions, _lLayout, _rResult };
		const uint64_t ui64Size = _lLayout.ui64FileSize;
		constexpr uint32_t ui32Chunk = 1024 * 1024;
		std::vector<uint8_t> vBuffer( ui32Chunk );
		uint64_t ui64Off = 0;
		if ( fFile.MovePointerTo( 0 ) != 0 ) { return false; }
		while ( ui64Off < ui64Size && !sScanner.bStop ) {
			if ( _abCancel ) {
				_rResult.bCancelled = true;
				return false;
			}
			const uint32_t ui32Want = uint32_t( std::min<uint64_t>( ui32Chunk, ui64Size - ui64Off ) );
			const DWORD dwGot = fFile.Read( vBuffer.data(), ui32Want );
			if ( dwGot == 0 ) {
				_rResult.bReadError = true;
				break;
			}
			for ( DWORD I = 0; I < dwGot && !sScanner.bStop; ++I ) { sScanner.Feed( vBuffer[I], ui64Off + I ); }
			ui64Off += dwGot;
			_aui64Progress = ui64Off;
			if ( dwGot < ui32Want ) {
				_rResult.bReadError = true;
				break;
			}
		}
		sScanner.Finish( ui64Off );
		_rResult.ui64Scanned = ui64Off;
		std::stable_sort( _rResult.vStrings.begin(), _rResult.vStrings.end(), []( const MX_STRING &_sA, const MX_STRING &_sB ) { return _sA.ui64Offset < _sB.ui64Offset; } );
		_rResult.ui64Milliseconds = uint64_t( std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now() - aStart ).count() );
		return true;
	}

	/**
	 * Classifies text.
	 *
	 * \param _pwcText The text.
	 * \param _sLen The number of characters.
	 * \param _ui8Quality Receives the quality (0 to 100).
	 * \return Returns the category (MX_CATEGORY).
	 **/
	uint8_t CPeStrings::Classify( const wchar_t * _pwcText, size_t _sLen, uint8_t &_ui8Quality ) {
		_ui8Quality = Quality( _pwcText, _sLen );
		if ( !_sLen ) { return MX_C_OTHER; }
		auto fStructured = [&]( uint8_t _ui8Cat ) {
			_ui8Quality = std::max<uint8_t>( _ui8Quality, 95 );
			return _ui8Cat;
		};
		if ( MatchUrl( _pwcText, _sLen ) ) { return fStructured( MX_C_URL ); }
		if ( MatchEmail( _pwcText, _sLen ) ) { return fStructured( MX_C_EMAIL ); }
		if ( MatchGuid( _pwcText, _sLen ) ) { return fStructured( MX_C_GUID ); }
		if ( MatchRegistry( _pwcText, _sLen ) ) { return fStructured( MX_C_REGISTRY ); }
		if ( MatchPath( _pwcText, _sLen ) ) { return fStructured( MX_C_PATH ); }
		bool bIpLike = false;
		if ( MatchVersion( _pwcText, _sLen, bIpLike ) ) { return fStructured( bIpLike ? MX_C_IP : MX_C_VERSION ); }
		for ( size_t I = 0; I < _sLen; ++I ) {
			if ( !IsDigit( _pwcText[I] ) || (I && (IsDigit( _pwcText[I-1] ) || _pwcText[I-1] == L'.')) ) { continue; }
			size_t sEnd = 0;
			uint32_t ui32Parts[4] = {};
			if ( ParseDottedQuad( _pwcText, _sLen, I, sEnd, ui32Parts ) && ui32Parts[0] != 0 ) { return fStructured( MX_C_IP ); }
		}
		if ( _sLen >= 4 && ((_pwcText[0] == L'_' && _pwcText[1] == L'Z' && (IsLetter( _pwcText[2] ) || IsDigit( _pwcText[2] ))) || (_pwcText[0] == L'?' && (IsLetter( _pwcText[1] ) || _pwcText[1] == L'?' || _pwcText[1] == L'_'))) ) {
			bool bClean = true;
			for ( size_t I = 1; I < _sLen && bClean; ++I ) {
				const wchar_t wcC = _pwcText[I];
				bClean = IsLetter( wcC ) || IsDigit( wcC ) || wcC == L'_' || wcC == L'@' || wcC == L'?' || wcC == L'$' || wcC == L'.';
			}
			if ( bClean ) {
				_ui8Quality = std::max<uint8_t>( _ui8Quality, 90 );
				return MX_C_IDENTIFIER;
			}
		}
		if ( MatchFormat( _pwcText, _sLen ) ) {
			if ( _ui8Quality >= 30 ) { _ui8Quality = std::max<uint8_t>( _ui8Quality, 70 ); }
			return MX_C_FORMAT;
		}
		bool bAllHex = _sLen >= 16;
		bool bAllB64 = _sLen >= 20;
		bool bUpper = false, bLower = false, bDigit = false, bSpace = false, bLetter = false;
		size_t sPad = 0;
		size_t sHexStart = (_sLen > 2 && _pwcText[0] == L'0' && (_pwcText[1] == L'x' || _pwcText[1] == L'X')) ? 2 : 0;
		for ( size_t I = 0; I < _sLen; ++I ) {
			const wchar_t wcC = _pwcText[I];
			bUpper = bUpper || (wcC >= L'A' && wcC <= L'Z');
			bLower = bLower || (wcC >= L'a' && wcC <= L'z');
			bDigit = bDigit || IsDigit( wcC );
			bSpace = bSpace || IsSpace( wcC );
			bLetter = bLetter || IsLetter( wcC );
			if ( I >= sHexStart && !IsHexDigit( wcC ) ) { bAllHex = false; }
			if ( wcC == L'=' ) {
				if ( I + 2 < _sLen ) { bAllB64 = false; }
				++sPad;
			}
			else if ( sPad || !(IsLetter( wcC ) || IsDigit( wcC ) || wcC == L'+' || wcC == L'/') ) { bAllB64 = false; }
		}
		if ( bAllHex && ((_sLen - sHexStart) % 2) == 0 && bDigit ) { return fStructured( MX_C_HEX ); }
		if ( bAllB64 && (_sLen % 4) == 0 && bUpper && bLower && bDigit ) { return fStructured( MX_C_BASE64 ); }
		if ( !bSpace && _sLen >= 3 && bLetter ) {
			const wchar_t wcF = _pwcText[0];
			bool bId = IsLetter( wcF ) || wcF == L'_' || wcF == L'?' || wcF == L'@' || wcF == L'.' || wcF == L'$';
			for ( size_t I = 1; I < _sLen && bId; ++I ) {
				const wchar_t wcC = _pwcText[I];
				bId = IsLetter( wcC ) || IsDigit( wcC ) || wcC == L'_' || wcC == L'@' || wcC == L'$' || wcC == L'?' || wcC == L'.' || wcC == L':' || wcC == L'<' || wcC == L'>' || wcC == L'~' || wcC == L'-';
			}
			if ( bId ) { return MX_C_IDENTIFIER; }
		}
		if ( bSpace ) {
			size_t sLetters = 0, sNonSpace = 0;
			for ( size_t I = 0; I < _sLen; ++I ) {
				if ( IsSpace( _pwcText[I] ) ) { continue; }
				++sNonSpace;
				sLetters += (IsLetter( _pwcText[I] ) || _pwcText[I] >= 0xA0) ? 1 : 0;
			}
			if ( sNonSpace && sLetters * 2 >= sNonSpace ) { return MX_C_TEXT; }
		}
		else {
			bool bWide = false;
			for ( size_t I = 0; I < _sLen && !bWide; ++I ) { bWide = _pwcText[I] >= 0xA0; }
			if ( bWide && _ui8Quality >= 50 ) { return MX_C_TEXT; }
		}
		return MX_C_OTHER;
	}

	/**
	 * Determines whether a category is an indicator worth reviewing.
	 *
	 * \param _ui8Category The category (MX_CATEGORY).
	 * \return Returns true for URLs, e-mail and IP addresses, registry keys, paths, GUIDs, and Base64 data.
	 **/
	bool CPeStrings::IsInteresting( uint8_t _ui8Category ) {
		switch ( _ui8Category ) {
			case MX_C_URL : {}			MX_FALLTHROUGH
			case MX_C_EMAIL : {}		MX_FALLTHROUGH
			case MX_C_IP : {}			MX_FALLTHROUGH
			case MX_C_REGISTRY : {}		MX_FALLTHROUGH
			case MX_C_PATH : {}			MX_FALLTHROUGH
			case MX_C_GUID : {}			MX_FALLTHROUGH
			case MX_C_BASE64 : { return true; }
			default : { return false; }
		}
	}

	/**
	 * Gets the stored text of a string.
	 *
	 * \param _rResult The result.
	 * \param _sString The string.
	 * \return Returns the text (possibly truncated; see MX_SF_TRUNCATED).
	 **/
	std::wstring CPeStrings::Text( const MX_RESULT &_rResult, const MX_STRING &_sString ) {
		if ( uint64_t( _sString.ui32TextStart ) + _sString.ui32TextLen > _rResult.vText.size() ) { return std::wstring(); }
		return std::wstring( _rResult.vText.data() + _sString.ui32TextStart, _sString.ui32TextLen );
	}

	/**
	 * Decodes the bytes of a string.
	 *
	 * \param _ui8Encoding The encoding (MX_ENCODING).
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the text.
	 **/
	std::wstring CPeStrings::Decode( uint8_t _ui8Encoding, const uint8_t * _pui8Bytes, size_t _sSize ) {
		std::wstring wsRet;
		if ( !_pui8Bytes ) { return wsRet; }
		if ( _ui8Encoding == MX_E_UTF16 ) {
			for ( size_t I = 0; I + 1 < _sSize; I += 2 ) { wsRet.push_back( wchar_t( _pui8Bytes[I] | (uint16_t( _pui8Bytes[I+1] ) << 8) ) ); }
			return wsRet;
		}
		for ( size_t I = 0; I < _sSize; ) {
			const uint8_t ui8B = _pui8Bytes[I];
			uint32_t ui32Len = 1, ui32Cp = ui8B;
			if ( ui8B >= 0xF0 && ui8B <= 0xF4 ) { ui32Len = 4; ui32Cp = ui8B & 0x07; }
			else if ( ui8B >= 0xE0 ) { ui32Len = 3; ui32Cp = ui8B & 0x0F; }
			else if ( ui8B >= 0xC2 && ui8B <= 0xDF ) { ui32Len = 2; ui32Cp = ui8B & 0x1F; }
			else if ( ui8B >= 0x80 ) { ui32Cp = 0xFFFD; }
			if ( ui32Len > 1 ) {
				if ( I + ui32Len > _sSize ) {
					wsRet.push_back( wchar_t( 0xFFFD ) );
					break;
				}
				for ( uint32_t J = 1; J < ui32Len; ++J ) { ui32Cp = (ui32Cp << 6) | (_pui8Bytes[I+J] & 0x3F); }
			}
			if ( ui32Cp > 0xFFFF && ui32Cp <= 0x10FFFF ) {
				ui32Cp -= 0x10000;
				wsRet.push_back( wchar_t( 0xD800 + (ui32Cp >> 10) ) );
				wsRet.push_back( wchar_t( 0xDC00 + (ui32Cp & 0x3FF) ) );
			}
			else { wsRet.push_back( wchar_t( ui32Cp > 0x10FFFF ? 0xFFFD : ui32Cp ) ); }
			I += ui32Len;
		}
		return wsRet;
	}

	/**
	 * Finds code and data that refer to an RVA.
	 *
	 * \param _poPe The PE file.
	 * \param _rRelocs The base relocations of the file.
	 * \param _ui32Rva The RVA.
	 * \return Returns up to MX_MAX_REFERENCES references, sorted by RVA.
	 **/
	std::vector<CPeStrings::MX_REFERENCE> CPeStrings::FindReferences( const CPeObject &_poPe, const CPeRelocations &_rRelocs, uint32_t _ui32Rva ) {
		std::vector<MX_REFERENCE> vRet;
		const bool bIs64 = _poPe.Is64() != FALSE;
		const uint64_t ui64Va = _poPe.ImageBase() + _ui32Rva;
		const uint32_t ui32Ptr = bIs64 ? 8 : 4;
		const uint16_t ui16Machine = _poPe.CoffHeader().Machine;
		const auto & vSections = _poPe.Sections();
		auto fSection = [&]( uint64_t _ui64Rva ) -> size_t {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const uint64_t ui64Size = std::max<uint64_t>( vSections[I].Misc.VirtualSize, vSections[I].SizeOfRawData );
				if ( _ui64Rva >= vSections[I].VirtualAddress && _ui64Rva - vSections[I].VirtualAddress < ui64Size ) { return I; }
			}
			return SIZE_MAX;
		};
		std::vector<uint32_t> vRelocated;
		for ( auto & aEntry : _rRelocs.Entries() ) {
			if ( vRet.size() >= MX_MAX_REFERENCES ) { break; }
			if ( !CPeRelocations::KindIsAddress( aEntry.ui32Kind ) || aEntry.ui32Width < 4 || aEntry.ui32Width > 8 ) { continue; }
			uint8_t ui8Bytes[8] = {};
			if ( _poPe.ReadRelocBytes( aEntry.ui64TargetRva, ui8Bytes, aEntry.ui32Width ) != aEntry.ui32Width ) { continue; }
			uint64_t ui64V = 0;
			for ( uint32_t I = aEntry.ui32Width; I-- > 0; ) { ui64V = (ui64V << 8) | ui8Bytes[I]; }
			if ( ui64V == ui64Va || (aEntry.ui32Width == 4 && ui64V == (ui64Va & 0xFFFFFFFFULL) && !bIs64) ) {
				MX_REFERENCE rRef;
				rRef.ui32Rva = uint32_t( aEntry.ui64TargetRva );
				rRef.ui8Kind = MX_RK_RELOCATION;
				rRef.sSection = fSection( aEntry.ui64TargetRva );
				vRet.push_back( rRef );
				vRelocated.push_back( rRef.ui32Rva );
			}
		}
		std::sort( vRelocated.begin(), vRelocated.end() );
		uint64_t ui64Scanned = 0;
		for ( size_t S = 0; S < vSections.size() && vRet.size() < MX_MAX_REFERENCES; ++S ) {
			const auto & aSect = vSections[S];
			uint32_t ui32Raw = aSect.SizeOfRawData;
			if ( aSect.Misc.VirtualSize && aSect.Misc.VirtualSize < ui32Raw ) { ui32Raw = aSect.Misc.VirtualSize; }
			if ( !ui32Raw || uint64_t( aSect.PointerToRawData ) + ui32Raw > _poPe.FileSize() || ui64Scanned + ui32Raw > 512ULL * 1024 * 1024 ) { continue; }
			std::vector<uint8_t> vData( ui32Raw );
			if ( !_poPe.ReadFileBytes( aSect.PointerToRawData, vData.data(), ui32Raw ) ) { continue; }
			ui64Scanned += ui32Raw;
			const bool bCode = (aSect.Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) != 0;
			for ( uint32_t I = 0; I + 4 <= ui32Raw && vRet.size() < MX_MAX_REFERENCES; ++I ) {
				const uint32_t ui32Here = aSect.VirtualAddress + I;
				const uint32_t ui32D = uint32_t( vData[I] ) | (uint32_t( vData[I+1] ) << 8) | (uint32_t( vData[I+2] ) << 16) | (uint32_t( vData[I+3] ) << 24);
				if ( !bCode && (I % ui32Ptr) == 0 && I + ui32Ptr <= ui32Raw ) {
					uint64_t ui64V = ui32D;
					if ( ui32Ptr == 8 ) { ui64V |= uint64_t( uint32_t( vData[I+4] ) | (uint32_t( vData[I+5] ) << 8) | (uint32_t( vData[I+6] ) << 16) | (uint32_t( vData[I+7] ) << 24) ) << 32; }
					if ( ui64V == ui64Va && !std::binary_search( vRelocated.begin(), vRelocated.end(), ui32Here ) ) {
						MX_REFERENCE rRef;
						rRef.ui32Rva = ui32Here;
						rRef.ui8Kind = MX_RK_ABSOLUTE;
						rRef.sSection = S;
						vRet.push_back( rRef );
					}
				}
				if ( !bCode || I == 0 ) { continue; }
				if ( !bIs64 && ui32D == uint32_t( ui64Va ) && (vData[I-1] == 0x68 || (vData[I-1] >= 0xB8 && vData[I-1] <= 0xBF)) && !std::binary_search( vRelocated.begin(), vRelocated.end(), ui32Here ) ) {
					MX_REFERENCE rRef;
					rRef.ui32Rva = ui32Here;
					rRef.ui8Kind = MX_RK_IMMEDIATE;
					rRef.sSection = S;
					vRet.push_back( rRef );
				}
				if ( bIs64 && ui16Machine == 0x8664 && I >= 2 && (vData[I-1] & 0xC7) == 0x05 && (vData[I-2] == 0x8D || vData[I-2] == 0x8B) ) {
					const int64_t i64Target = int64_t( ui32Here ) + 4 + int32_t( ui32D );
					if ( i64Target == int64_t( _ui32Rva ) ) {
						MX_REFERENCE rRef;
						rRef.ui32Rva = ui32Here;
						rRef.ui8Kind = MX_RK_RIP_RELATIVE;
						rRef.sSection = S;
						vRet.push_back( rRef );
					}
				}
			}
		}
		std::sort( vRet.begin(), vRet.end(), []( const MX_REFERENCE &_rA, const MX_REFERENCE &_rB ) { return _rA.ui32Rva < _rB.ui32Rva; } );
		return vRet;
	}

	/**
	 * Escapes text as a C string literal body.
	 *
	 * \param _wsText The text.
	 * \return Returns the escaped text without quotes.
	 **/
	std::wstring CPeStrings::Escape( const std::wstring &_wsText ) {
		std::wstring wsRet;
		const wchar_t wcBack = L'\\';
		for ( wchar_t wcC : _wsText ) {
			switch ( wcC ) {
				case L'\\' : { wsRet.push_back( wcBack ); wsRet.push_back( wcBack ); break; }
				case L'"' : { wsRet.push_back( wcBack ); wsRet.push_back( L'"' ); break; }
				case L'\n' : { wsRet.push_back( wcBack ); wsRet.push_back( L'n' ); break; }
				case L'\r' : { wsRet.push_back( wcBack ); wsRet.push_back( L'r' ); break; }
				case L'\t' : { wsRet.push_back( wcBack ); wsRet.push_back( L't' ); break; }
				default : {
					if ( wcC < 0x20 || wcC == 0x7F ) {
						const uint32_t ui32Hi = (wcC >> 4) & 0xF, ui32Lo = wcC & 0xF;
						wsRet.push_back( wcBack );
						wsRet.push_back( L'x' );
						wsRet.push_back( wchar_t( ui32Hi < 10 ? L'0' + ui32Hi : L'A' + (ui32Hi - 10) ) );
						wsRet.push_back( wchar_t( ui32Lo < 10 ? L'0' + ui32Lo : L'A' + (ui32Lo - 10) ) );
					}
					else { wsRet.push_back( wcC ); }
				}
			}
		}
		return wsRet;
	}

	/**
	 * Gets the name of an encoding.
	 *
	 * \param _ui8Encoding The encoding (MX_ENCODING).
	 * \return Returns the name.
	 **/
	std::wstring CPeStrings::EncodingName( uint8_t _ui8Encoding ) {
		switch ( _ui8Encoding ) {
			case MX_E_ASCII : { return _DEC_WS_266E1849_ASCII; }
			case MX_E_UTF8 : { return _DEC_WS_0E813C50_UTF_8; }
			default : { return _DEC_WS_7D255E5B_UTF_16LE; }
		}
	}

	/**
	 * Gets the name of a category.
	 *
	 * \param _ui8Category The category (MX_CATEGORY).
	 * \return Returns the name.
	 **/
	std::wstring CPeStrings::CategoryName( uint8_t _ui8Category ) {
		switch ( _ui8Category ) {
			case MX_C_URL : { return _DEC_WS_62D10724_URL; }
			case MX_C_EMAIL : { return _DEC_WS_A764A29D_E_mail; }
			case MX_C_IP : { return _DEC_WS_9A23D7C3_IP_address; }
			case MX_C_REGISTRY : { return _DEC_WS_34DE7F5C_Registry; }
			case MX_C_PATH : { return _DEC_WS_AB662431_Path; }
			case MX_C_GUID : { return _DEC_WS_1DFA2206_GUID; }
			case MX_C_FORMAT : { return _DEC_WS_494EBF64_Format_string; }
			case MX_C_BASE64 : { return _DEC_WS_C83E3740_Base64; }
			case MX_C_HEX : { return _DEC_WS_ECD3E9A4_Hex_data; }
			case MX_C_VERSION : { return _DEC_WS_70A1EA5F_Version; }
			case MX_C_IDENTIFIER : { return _DEC_WS_387380BA_Identifier; }
			case MX_C_TEXT : { return _DEC_WS_9BB908F9_Text; }
			default : { return _DEC_WS_18991A24_Other; }
		}
	}

	/**
	 * Gets the name of an origin.
	 *
	 * \param _ui8Origin The origin (MX_ORIGIN).
	 * \return Returns the name.
	 **/
	std::wstring CPeStrings::OriginName( uint8_t _ui8Origin ) {
		switch ( _ui8Origin ) {
			case MX_O_IMPORT_MODULE : { return _DEC_WS_77DBC6BD_Imported_DLL_name; }
			case MX_O_IMPORT_NAME : { return _DEC_WS_C4DB7BB2_Imported_function_name; }
			case MX_O_EXPORT_MODULE : { return _DEC_WS_EF7F2DBA_Export_module_name; }
			case MX_O_EXPORT_NAME : { return _DEC_WS_E7FE5B7B_Exported_function_name; }
			case MX_O_SECTION_NAME : { return _DEC_WS_B82E3EEB_Section_name; }
			case MX_O_PDB_PATH : { return _DEC_WS_57F40E65_CodeView_PDB_path; }
			case MX_O_RESOURCES : { return _DEC_WS_6A2F6F32_Resource_data; }
			case MX_O_CLR : { return _DEC_WS_20999F68__NET_metadata; }
			case MX_O_DEBUG : { return _DEC_WS_DBAFB553_Debug_directory; }
			case MX_O_CERTIFICATE : { return _DEC_WS_0B59D20D_Certificate_table; }
			case MX_O_HEADERS : { return _DEC_WS_38BE7619_Headers; }
			default : { return _DEC_WS_8C6D258C_Unattributed; }
		}
	}

	/**
	 * Gets the name of a reference kind.
	 *
	 * \param _ui8Kind The kind (MX_REFERENCE_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeStrings::ReferenceKindName( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_RK_RELOCATION : { return _DEC_WS_E7346720_Relocated_pointer; }
			case MX_RK_ABSOLUTE : { return _DEC_WS_5081CDCE_Absolute_pointer_in_data; }
			case MX_RK_IMMEDIATE : { return _DEC_WS_87569CC4_Immediate_operand__push_mov_; }
			default : { return _DEC_WS_3C4FB931_RIP_relative_lea_mov; }
		}
	}

	/**
	 * Determines whether a UTF-16 code unit can be part of a string.
	 *
	 * \param _ui16Unit The unit.
	 * \param _bCjk True to accept CJK and Hangul.
	 * \return Returns true if the unit is accepted.
	 **/
	bool CPeStrings::Utf16Accepted( uint16_t _ui16Unit, bool _bCjk ) {
		const uint16_t U = _ui16Unit;
		if ( U < 0x80 ) { return IsAsciiPrintable( U ); }
		if ( (U >= 0xA0 && U <= 0x17F) || (U >= 0x386 && U <= 0x3CE) || (U >= 0x410 && U <= 0x44F) || U == 0x401 || U == 0x451 ) { return U != 0xAD; }
		switch ( U ) {
			case 0x2013 : {}		MX_FALLTHROUGH
			case 0x2014 : {}		MX_FALLTHROUGH
			case 0x2018 : {}		MX_FALLTHROUGH
			case 0x2019 : {}		MX_FALLTHROUGH
			case 0x201C : {}		MX_FALLTHROUGH
			case 0x201D : {}		MX_FALLTHROUGH
			case 0x2022 : {}		MX_FALLTHROUGH
			case 0x2026 : {}		MX_FALLTHROUGH
			case 0x20AC : {}		MX_FALLTHROUGH
			case 0x2122 : { return true; }
			default : {}
		}
		if ( !_bCjk ) { return false; }
		return (U >= 0x3000 && U <= 0x30FF) || (U >= 0x4E00 && U <= 0x9FFF) || (U >= 0xAC00 && U <= 0xD7A3) || (U >= 0xFF01 && U <= 0xFF5E);
	}

}	// namespace mx
