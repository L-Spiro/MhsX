#include "MXSymbolSettingsDialog.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

namespace mx {

	CSymbolSettingsDialog::CSymbolSettingsDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_psSettings( reinterpret_cast<CSymbolManager::MX_SETTINGS *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * Handles WM_INITDIALOG.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CSymbolSettingsDialog::InitDialog() {
		if ( m_psSettings ) {
			const CSymbolManager::MX_SETTINGS & sSet = (*m_psSettings);
			SetChildText( CSymbolSettingsLayout::MX_SSI_PATHS, JoinLines( sSet.vSearchPaths ) );
			SetChildText( CSymbolSettingsLayout::MX_SSI_CACHE, sSet.wsCacheDir );
			SetChildText( CSymbolSettingsLayout::MX_SSI_SERVERS, JoinLines( sSet.vServers ) );
			SetChildText( CSymbolSettingsLayout::MX_SSI_PRIVATE, sSet.wsPrivateServer );
			SetChildText( CSymbolSettingsLayout::MX_SSI_LIMIT, std::to_wstring( sSet.ui32CacheLimitMb ) );
			SetChildText( CSymbolSettingsLayout::MX_SSI_TIMEOUT, std::to_wstring( sSet.ui32TimeoutSec ) );
			const WORD wChecks[] = { CSymbolSettingsLayout::MX_SSI_MICROSOFT, CSymbolSettingsLayout::MX_SSI_AUTOLOAD, CSymbolSettingsLayout::MX_SSI_OFFLINE };
			const bool bValues[] = { sSet.bMicrosoftServer, sSet.bAutoLoad, sSet.bOffline };
			for ( size_t I = 0; I < std::size( wChecks ); ++I ) {
				CWidget * pwCheck = FindChild( wChecks[I] );
				if ( pwCheck ) { pwCheck->SetCheck( bValues[I] ); }
			}
			CWidget * pwCache = FindChild( CSymbolSettingsLayout::MX_SSI_CACHE );
			if ( pwCache ) {
				const std::wstring wsCue = CSymbolManager::Instance().CacheDir();
				::SendMessageW( pwCache->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(wsCue.c_str()) );
			}
			CWidget * pwCombo = FindChild( CSymbolSettingsLayout::MX_SSI_CHECKSUM );
			if ( pwCombo ) {
				const std::wstring wsItems[3] = { _DEC_WS_E3E8C4AB_Ignore_checksums, _DEC_WS_B384EDA0_Verify__warn_on_mismatch, _DEC_WS_97119731_Verify__reject_mismatches };
				for ( auto & aItem : wsItems ) { ::SendMessageW( pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
				::SendMessageW( pwCombo->Wnd(), CB_SETCURSEL, std::min<uint32_t>( sSet.ui32ChecksumMode, 2 ), 0 );
			}
		}
		return CParent::InitDialog();
	}

	/**
	 * Handles WM_CLOSE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CSymbolSettingsDialog::Close() {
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
	CWidget::LSW_HANDLED CSymbolSettingsDialog::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case CSymbolSettingsLayout::MX_SSI_OK : {
				if ( !m_psSettings ) {
					::EndDialog( Wnd(), FALSE );
					break;
				}
				try {
					CSymbolManager::MX_SETTINGS sNew = (*m_psSettings);
					sNew.vSearchPaths = Lines( ChildText( CSymbolSettingsLayout::MX_SSI_PATHS ) );
					std::vector<std::wstring> vCache = Lines( ChildText( CSymbolSettingsLayout::MX_SSI_CACHE ) );
					sNew.wsCacheDir = vCache.size() ? vCache[0] : std::wstring();
					sNew.vServers = Lines( ChildText( CSymbolSettingsLayout::MX_SSI_SERVERS ) );
					std::vector<std::wstring> vPrivate = Lines( ChildText( CSymbolSettingsLayout::MX_SSI_PRIVATE ) );
					sNew.wsPrivateServer = vPrivate.size() ? vPrivate[0] : std::wstring();
					std::vector<std::wstring> vBad;
					for ( auto & aServer : sNew.vServers ) {
						if ( !IsHttpUrl( aServer ) ) { vBad.push_back( aServer ); }
					}
					if ( sNew.wsPrivateServer.size() && !IsHttpUrl( sNew.wsPrivateServer ) ) { vBad.push_back( sNew.wsPrivateServer ); }
					if ( vBad.size() ) {
						const std::wstring wsTitle = _DEC_WS_72AF9047_Symbol_Settings;
						const std::wstring wsError = _DEC_WS_FC9CA4BA_Symbol_servers_must_be_http____or_https____URLs___Put_local_and_network_folders_in_Search_folders_instead_ +
							std::wstring( { L'\r', L'\n', L'\r', L'\n' } ) + vBad[0];
						lsw::CBase::MessageBoxError( Wnd(), wsError.c_str(), wsTitle.c_str() );
						break;
					}
					auto fNumber = [&]( WORD _wChild, uint32_t _ui32Min, uint32_t _ui32Max, uint32_t _ui32Default ) {
						const std::wstring wsText = ChildText( _wChild );
						uint64_t ui64V = 0;
						bool bAny = false;
						for ( wchar_t wcC : wsText ) {
							if ( wcC < L'0' || wcC > L'9' ) { continue; }
							bAny = true;
							ui64V = std::min<uint64_t>( ui64V * 10 + uint64_t( wcC - L'0' ), 0xFFFFFFFFULL );
						}
						return bAny ? uint32_t( std::clamp<uint64_t>( ui64V, _ui32Min, _ui32Max ) ) : _ui32Default;
					};
					sNew.ui32CacheLimitMb = fNumber( CSymbolSettingsLayout::MX_SSI_LIMIT, 64, 1024 * 1024, 4096 );
					sNew.ui32TimeoutSec = fNumber( CSymbolSettingsLayout::MX_SSI_TIMEOUT, 1, 600, 30 );
					CWidget * pwCheck = FindChild( CSymbolSettingsLayout::MX_SSI_MICROSOFT );
					sNew.bMicrosoftServer = pwCheck && pwCheck->IsChecked();
					pwCheck = FindChild( CSymbolSettingsLayout::MX_SSI_AUTOLOAD );
					sNew.bAutoLoad = pwCheck && pwCheck->IsChecked();
					pwCheck = FindChild( CSymbolSettingsLayout::MX_SSI_OFFLINE );
					sNew.bOffline = pwCheck && pwCheck->IsChecked();
					CWidget * pwCombo = FindChild( CSymbolSettingsLayout::MX_SSI_CHECKSUM );
					const LRESULT lrSel = pwCombo ? ::SendMessageW( pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : CB_ERR;
					sNew.ui32ChecksumMode = (lrSel >= 0 && lrSel <= 2) ? uint32_t( lrSel ) : CSymbolManager::MX_CM_WARN;
					(*m_psSettings) = std::move( sNew );
					::EndDialog( Wnd(), TRUE );
				}
				catch ( ... ) { ::EndDialog( Wnd(), FALSE ); }
				break;
			}
			case CSymbolSettingsLayout::MX_SSI_CANCEL : {
				::EndDialog( Wnd(), FALSE );
				break;
			}
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_COMMAND from a menu or accelerator.
	 *
	 * \param _wId The command.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CSymbolSettingsDialog::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDCANCEL : {}									MX_FALLTHROUGH
			case CSymbolSettingsLayout::MX_SSI_CANCEL : { return Close(); }
		}
		return CParent::MenuCommand( _wId );
	}

	/**
	 * Gets the text of a child.
	 *
	 * \param _wId The child.
	 * \return Returns the text.
	 **/
	std::wstring CSymbolSettingsDialog::ChildText( WORD _wId ) {
		CWidget * pwChild = FindChild( _wId );
		return pwChild ? pwChild->GetTextW() : std::wstring();
	}

	/**
	 * Sets the text of a child.
	 *
	 * \param _wId The child.
	 * \param _wsText The text.
	 **/
	void CSymbolSettingsDialog::SetChildText( WORD _wId, const std::wstring &_wsText ) {
		CWidget * pwChild = FindChild( _wId );
		if ( pwChild ) { pwChild->SetTextW( _wsText.c_str() ); }
	}

	/**
	 * Splits text into trimmed, non-empty lines.
	 *
	 * \param _wsText The text.
	 * \return Returns the lines.
	 **/
	std::vector<std::wstring> CSymbolSettingsDialog::Lines( const std::wstring &_wsText ) {
		std::vector<std::wstring> vRet;
		std::wstring wsLine;
		auto fFlush = [&]() {
			size_t sStart = 0, sEnd = wsLine.size();
			while ( sStart < sEnd && (wsLine[sStart] == L' ' || wsLine[sStart] == L'\t') ) { ++sStart; }
			while ( sEnd > sStart && (wsLine[sEnd-1] == L' ' || wsLine[sEnd-1] == L'\t') ) { --sEnd; }
			if ( sEnd > sStart && vRet.size() < 256 ) { vRet.push_back( wsLine.substr( sStart, sEnd - sStart ) ); }
			wsLine.clear();
		};
		for ( wchar_t wcC : _wsText ) {
			if ( wcC == L'\r' || wcC == L'\n' ) { fFlush(); }
			else { wsLine.push_back( wcC ); }
		}
		fFlush();
		return vRet;
	}

	/**
	 * Joins lines with CR LF.
	 *
	 * \param _vLines The lines.
	 * \return Returns the text.
	 **/
	std::wstring CSymbolSettingsDialog::JoinLines( const std::vector<std::wstring> &_vLines ) {
		std::wstring wsRet;
		for ( size_t I = 0; I < _vLines.size(); ++I ) {
			if ( I ) {
				wsRet.push_back( L'\r' );
				wsRet.push_back( L'\n' );
			}
			wsRet += _vLines[I];
		}
		return wsRet;
	}

	/**
	 * Determines whether a URL uses http or https.
	 *
	 * \param _wsUrl The URL.
	 * \return Returns true if the URL starts with http:// or https://.
	 **/
	bool CSymbolSettingsDialog::IsHttpUrl( const std::wstring &_wsUrl ) {
		std::wstring wsLower;
		for ( size_t I = 0; I < _wsUrl.size() && I < 8; ++I ) { wsLower.push_back( (_wsUrl[I] >= L'A' && _wsUrl[I] <= L'Z') ? wchar_t( _wsUrl[I] + 32 ) : _wsUrl[I] ); }
		const std::wstring wsHttp = _DEC_WS_42DA11CA_http___, wsHttps = _DEC_WS_FED15547_https___;
		return (wsLower.compare( 0, wsHttp.size(), wsHttp ) == 0 && _wsUrl.size() > wsHttp.size()) || (wsLower.compare( 0, wsHttps.size(), wsHttps ) == 0 && _wsUrl.size() > wsHttps.size());
	}

}	// namespace mx
