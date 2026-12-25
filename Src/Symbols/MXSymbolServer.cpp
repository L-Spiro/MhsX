#include "MXSymbolServer.h"
#include "../Files/MXFile.h"
#include "../Utilities/MXUtilities.h"

#include <winhttp.h>

#include <algorithm>
#include <vector>

namespace mx {

	// == Functions.
	/**
	 * Downloads a file.  Only http and https URLs are accepted.
	 *
	 * \param _wsUrl The URL.
	 * \param _wsDest The file to create (replaced if it exists).
	 * \param _ui32TimeoutSec The timeout for each network operation, in seconds.
	 * \param _bCancel Set to true to abandon the download.
	 * \param _ui64MaxBytes The largest file accepted.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the file was downloaded completely.
	 **/
	bool CSymbolServer::Download( const std::wstring &_wsUrl, const std::wstring &_wsDest, uint32_t _ui32TimeoutSec, const std::atomic<bool> &_bCancel,
		uint64_t _ui64MaxBytes, std::wstring &_wsError ) {
		_wsError.clear();
		std::vector<wchar_t> vHost( 512 ), vPath( 8192 );
		URL_COMPONENTS ucUrl = {};
		ucUrl.dwStructSize = sizeof( ucUrl );
		ucUrl.lpszHostName = vHost.data();
		ucUrl.dwHostNameLength = DWORD( vHost.size() );
		ucUrl.lpszUrlPath = vPath.data();
		ucUrl.dwUrlPathLength = DWORD( vPath.size() );
		if ( !::WinHttpCrackUrl( _wsUrl.c_str(), DWORD( _wsUrl.size() ), 0, &ucUrl ) ) {
			_wsError = _DEC_WS_E1634506_The_server_URL_is_not_valid_;
			return false;
		}
		if ( ucUrl.nScheme != INTERNET_SCHEME_HTTPS && ucUrl.nScheme != INTERNET_SCHEME_HTTP ) {
			_wsError = _DEC_WS_FEA02FFB_Only_http_and_https_symbol_servers_are_supported_;
			return false;
		}
		const int iTimeout = int( std::min<uint64_t>( uint64_t( _ui32TimeoutSec ? _ui32TimeoutSec : 30 ) * 1000, 600000 ) );
		const std::wstring wsAgent = _DEC_WS_E8301ECE_Microsoft_Symbol_Server_10_0_0_0;
		HINTERNET hSession = ::WinHttpOpen( wsAgent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
		if ( !hSession ) {
			_wsError = _DEC_WS_3C848AAD_The_HTTP_session_could_not_be_created_;
			return false;
		}
		HINTERNET hConnect = NULL, hRequest = NULL;
		bool bOk = false;
		bool bCreated = false;
		do {
			::WinHttpSetTimeouts( hSession, iTimeout, iTimeout, iTimeout, iTimeout );
			hConnect = ::WinHttpConnect( hSession, vHost.data(), ucUrl.nPort, 0 );
			if ( !hConnect ) {
				_wsError = _DEC_WS_5D91AAA5_The_server_could_not_be_reached_;
				break;
			}
			const std::wstring wsVerb = _DEC_WS_6B9C6CFA_GET;
			hRequest = ::WinHttpOpenRequest( hConnect, wsVerb.c_str(), vPath.data(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, ucUrl.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0 );
			if ( !hRequest ) {
				_wsError = _DEC_WS_A6CB4F34_The_request_could_not_be_created_;
				break;
			}
			DWORD dwPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
			::WinHttpSetOption( hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &dwPolicy, sizeof( dwPolicy ) );
			if ( !::WinHttpSendRequest( hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0 ) || !::WinHttpReceiveResponse( hRequest, NULL ) ) {
				_wsError = _DEC_WS_BCA7C468_The_server_did_not_respond__error_ + std::to_wstring( ::GetLastError() ) + _DEC_WS_D94980DB___;
				break;
			}
			DWORD dwStatus = 0, dwSize = sizeof( dwStatus );
			if ( !::WinHttpQueryHeaders( hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &dwStatus, &dwSize, WINHTTP_NO_HEADER_INDEX ) ) {
				_wsError = _DEC_WS_ED448DD7_The_response_has_no_status_;
				break;
			}
			if ( dwStatus != 200 ) {
				_wsError = dwStatus == 404 ? _DEC_WS_DFE51FC3_Not_on_this_server__HTTP_404__ : (_DEC_WS_8AE873C6_The_server_answered_HTTP_ + std::to_wstring( dwStatus ) + _DEC_WS_0ED4E242__);
				break;
			}
			CFile fOut;
			if ( !fOut.CreateNewFile( _wsDest.c_str(), FALSE ) ) {
				_wsError = _DEC_WS_85B19F2E_The_cache_file_could_not_be_created_;
				break;
			}
			bCreated = true;
			std::vector<uint8_t> vBuffer( 256 * 1024 );
			uint64_t ui64Total = 0;
			bool bFailed = false;
			for ( ;; ) {
				if ( _bCancel ) {
					_wsError = _DEC_WS_4470437A_Cancelled_;
					bFailed = true;
					break;
				}
				DWORD dwRead = 0;
				if ( !::WinHttpReadData( hRequest, vBuffer.data(), DWORD( vBuffer.size() ), &dwRead ) ) {
					_wsError = _DEC_WS_CDD315BD_The_download_was_interrupted_;
					bFailed = true;
					break;
				}
				if ( !dwRead ) { break; }
				ui64Total += dwRead;
				if ( ui64Total > _ui64MaxBytes ) {
					_wsError = _DEC_WS_8F4DB9B9_The_file_is_larger_than_the_remaining_cache_space_;
					bFailed = true;
					break;
				}
				if ( fOut.Write( vBuffer.data(), dwRead ) != dwRead ) {
					_wsError = _DEC_WS_586D90FC_The_cache_file_could_not_be_written_;
					bFailed = true;
					break;
				}
			}
			fOut.Close();
			bOk = !bFailed && ui64Total != 0;
			if ( !bFailed && !ui64Total ) { _wsError = _DEC_WS_998D112A_The_server_sent_an_empty_file_; }
		} while ( false );
		if ( hRequest ) { ::WinHttpCloseHandle( hRequest ); }
		if ( hConnect ) { ::WinHttpCloseHandle( hConnect ); }
		::WinHttpCloseHandle( hSession );
		if ( !bOk && bCreated ) { ::DeleteFileW( _wsDest.c_str() ); }
		return bOk;
	}

	/**
	 * Gets the default symbol-cache folder.
	 *
	 * \return Returns the folder under the user's local application data.
	 **/
	std::wstring CSymbolServer::DefaultCacheDir() {
		std::vector<wchar_t> vBuffer( 32768 );
		const std::wstring wsVar = _DEC_WS_A599D548_LOCALAPPDATA;
		const DWORD dwLen = ::GetEnvironmentVariableW( wsVar.c_str(), vBuffer.data(), DWORD( vBuffer.size() ) );
		std::wstring wsBase = (dwLen && dwLen < vBuffer.size()) ? std::wstring( vBuffer.data(), dwLen ) : std::wstring();
		if ( wsBase.empty() ) { return _DEC_WS_103E7419_Symbols; }
		if ( wsBase.back() != L'\\' ) { wsBase.push_back( L'\\' ); }
		return wsBase + _DEC_WS_A62F76BA_MHS_X + std::wstring( 1, L'\\' ) + _DEC_WS_103E7419_Symbols;
	}

}	// namespace mx
