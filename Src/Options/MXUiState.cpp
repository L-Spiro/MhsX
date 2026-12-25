#include "MXUiState.h"
#include "MXOptions.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"
#include "../Symbols/MXSymbolManager.h"
#include "../Utilities/MXUtilities.h"

#include <EEExpEval.h>

#include <algorithm>
#include <cmath>


namespace mx {

	/** The most nested levels of a saved splitter arrangement that are read. */
	static constexpr size_t												MX_UI_MAX_DEPTH = 32;

	/** The most kinds of views whose settings are read. */
	static constexpr size_t												MX_UI_MAX_STYLES = 64;

	/** The most settings of a kind of view that are read. */
	static constexpr size_t												MX_UI_MAX_STYLE_VALUES = 256;

	/** The most colors that are read. */
	static constexpr size_t												MX_UI_MAX_COLORS = 1024;

	/**
	 * Adds an object or array member to a JSON object or array.
	 *
	 * \param _peParent The JSON object or array.
	 * \param _sName The name of the member.
	 * \param _bArray If true, an array is added; otherwise an object.
	 * \return Returns the new member.
	 **/
	static lson::CJson::LSON_ELEMENT * MX_AddContainer( lson::CJson::LSON_ELEMENT * _peParent, const std::string &_sName, bool _bArray ) {
		_peParent->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
		lson::CJson::LSON_ELEMENT * peNew = _peParent->vObjectMembers.back().get();
		if ( _bArray ) { lson::CJson::CreateArrayElement( _sName, (*peNew) ); }
		else { lson::CJson::CreateObjectElement( _sName, (*peNew) ); }
		return peNew;
	}

	/**
	 * Adds a string member to a JSON object or array.
	 *
	 * \param _peParent The JSON object or array.
	 * \param _sName The name of the member.
	 * \param _wsValue The string.
	 **/
	static void MX_AddString( lson::CJson::LSON_ELEMENT * _peParent, const std::string &_sName, const std::wstring &_wsValue ) {
		_peParent->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
		lson::CJson::CreateStringElement( _sName, ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _wsValue ) ), (*_peParent->vObjectMembers.back()) );
	}

	// == Functions.
	/**
	 * Adds a file to the top of the recent files (moving it if it is already there).
	 *
	 * \param _wsPath The full path of the file.
	 **/
	void CUiState::AddRecentFile( const std::wstring &_wsPath ) {
		if ( _wsPath.empty() ) { return; }
		try {
			RemoveRecentFile( _wsPath );
			vRecentFiles.insert( vRecentFiles.begin(), CSecureWString( _wsPath ) );
			if ( vRecentFiles.size() > MX_MAX_RECENT_FILES ) { vRecentFiles.resize( MX_MAX_RECENT_FILES ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Removes a file from the recent files.
	 *
	 * \param _wsPath The full path of the file.
	 **/
	void CUiState::RemoveRecentFile( const std::wstring &_wsPath ) {
		vRecentFiles.erase( std::remove_if( vRecentFiles.begin(), vRecentFiles.end(), [&]( const CSecureWString &_swsThis ) {
			return ::_wcsicmp( _swsThis.c_str(), _wsPath.c_str() ) == 0;
		} ), vRecentFiles.end() );
	}

	/**
	 * Sets the bookmarks kept for a file (moving the file to the top of the list).  No bookmarks removes the file from the list.
	 *
	 * \param _wsPath The full path of the file.
	 * \param _vBookmarks The bookmarks.
	 **/
	void CUiState::SetFileBookmarks( const std::wstring &_wsPath, const std::vector<CBookmarks::MX_BOOKMARK> &_vBookmarks ) {
		if ( _wsPath.empty() ) { return; }
		try {
			vFileBookmarks.erase( std::remove_if( vFileBookmarks.begin(), vFileBookmarks.end(), [&]( const MX_FILE_BOOKMARKS &_fbThis ) {
				return ::_wcsicmp( _fbThis.wsPath.c_str(), _wsPath.c_str() ) == 0;
			} ), vFileBookmarks.end() );
			if ( _vBookmarks.empty() ) { return; }
			MX_FILE_BOOKMARKS fbNew;
			fbNew.wsPath = _wsPath;
			fbNew.vBookmarks.assign( _vBookmarks.begin(), _vBookmarks.begin() + std::min( _vBookmarks.size(), MX_MAX_BOOKMARKS ) );
			vFileBookmarks.insert( vFileBookmarks.begin(), std::move( fbNew ) );
			if ( vFileBookmarks.size() > MX_MAX_BOOKMARK_FILES ) { vFileBookmarks.resize( MX_MAX_BOOKMARK_FILES ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the bookmarks kept for a file.
	 *
	 * \param _wsPath The full path of the file.
	 * \return Returns the bookmarks or nullptr if none are kept for the file.
	 **/
	const std::vector<CBookmarks::MX_BOOKMARK> * CUiState::FileBookmarks( const std::wstring &_wsPath ) const {
		if ( _wsPath.empty() ) { return nullptr; }
		for ( const auto & fbThis : vFileBookmarks ) {
			if ( ::_wcsicmp( fbThis.wsPath.c_str(), _wsPath.c_str() ) == 0 ) { return &fbThis.vBookmarks; }
		}
		return nullptr;
	}

	/**
	 * Saves the state as a "Ui" member of a JSON object.
	 *
	 * \param _peRoot The JSON object.
	 * \return Returns true if the state was added.
	 **/
	bool CUiState::Save( lson::CJson::LSON_ELEMENT * _peRoot, const MX_OPTIONS &_oOptions ) const {
		if ( !_peRoot ) { return false; }
		try {
			lson::CJson::LSON_ELEMENT * peUi = MX_AddContainer( _peRoot, _DEC_S_B27B6212_Ui, false );
			MX_JSON_NUMBER( _DEC_S_70A1EA5F_Version, 2, peUi );
			if ( wMain.bValid ) { SaveWindow( wMain, _DEC_S_1F1A625A_Main, peUi ); }
			SaveStrings( _oOptions.vProcessHistory, _DEC_S_CB92E9AC_RecentFiles, peUi );
			SaveSymbols( peUi );

			lson::CJson::LSON_ELEMENT * peHex = MX_AddContainer( peUi, _DEC_S_BE50D00D_HexEditor, false );
			if ( wHexEditor.bValid ) { SaveWindowFields( wHexEditor, peHex ); }
			SaveStrings( vRecentFiles, _DEC_S_CB92E9AC_RecentFiles, peHex );
			if ( bHaveInspector ) { SaveInspector( sInspector, MX_AddContainer( peHex, _DEC_S_F02CD328_Inspector, false ) ); }

			lson::CJson::LSON_ELEMENT * peOptions = MX_AddContainer( peHex, _DEC_S_1F88C31B_Options, false );
			MX_AddString( peOptions, _DEC_S_21568D72_LastDirectory, std::wstring( _oOptions.heHexEditorOptions.wsLastOpenFileDirectory.c_str() ) );
			SaveStrings( _oOptions.heHexEditorOptions.vGoToHistory, _DEC_S_E706D6B9_GoToHistory, peOptions );
			SaveStrings( _oOptions.heHexEditorOptions.vLineSpacingHistory, _DEC_S_360F9DAB_LineSpacingHistory, peOptions );
			SaveStrings( _oOptions.heHexEditorOptions.vLineWidthHistory, _DEC_S_656D8F45_LineWidthHistory, peOptions );
			SaveStrings( _oOptions.heHexEditorOptions.vGroupWidthHistory, _DEC_S_4E2F59E0_GroupWidthHistory, peOptions );
			SaveStrings( _oOptions.heHexEditorOptions.vDivisionLinesHistory, _DEC_S_68683655_DivisionLinesHistory, peOptions );
			SaveStrings( _oOptions.heHexEditorOptions.vDivisionOffsetHistory, _DEC_S_BB928377_DivisionOffsetHistory, peOptions );
			MX_JSON_NUMBER( _DEC_S_8AEE46C0_StatusPositionFormat, _oOptions.heHexEditorOptions.ui32StatusPosFmt, peOptions );
			MX_JSON_NUMBER( _DEC_S_1F9500B3_StatusSizeFormat, _oOptions.heHexEditorOptions.ui32StatusSizeFmt, peOptions );
			MX_JSON_BOOL( _DEC_S_D946436A_StatusSizeCommas, _oOptions.heHexEditorOptions.bStatusSizeCommas, peOptions );
			MX_JSON_NUMBER( _DEC_S_D3CA7259_StatusSelectionFormat, _oOptions.heHexEditorOptions.ui32StatusSelFmt, peOptions );
			MX_JSON_NUMBER( _DEC_S_66AFB78D_StatusValueFormat, _oOptions.heHexEditorOptions.ui32StatusValueFmt, peOptions );

			if ( hsHexSettings.bValid ) { SaveHexSettings( hsHexSettings, MX_AddContainer( peHex, _DEC_S_1C33C293_Settings, false ) ); }
			if ( vFileBookmarks.size() ) { SaveFileBookmarks( vFileBookmarks, MX_AddContainer( peHex, _DEC_S_FA2343E3_Bookmarks, true ) ); }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Loads the state from the "Ui" member of the root object of a JSON file.  Values that are missing keep their current values.
	 *
	 * \param _pjJson The JSON file.
	 * \param _oOptions Receives the recent processes and the Hex Editor's histories.
	 * \return Returns true if the state was found.
	 **/
	bool CUiState::Load( lson::CJson * _pjJson, MX_OPTIONS &_oOptions ) {
		if ( !_pjJson || !_pjJson->GetContainer() ) { return false; }
		try {
			lson::CJsonContainer * pjcContainer = _pjJson->GetContainer();
			const lson::CJsonContainer::LSON_JSON_VALUE & jvRoot = pjcContainer->GetValue( pjcContainer->GetRoot() );
			if ( jvRoot.vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvUi = pjcContainer->GetMemberByName( jvRoot, _DEC_S_B27B6212_Ui );
			if ( !pjvUi || pjvUi->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }

			double dVersion = 1.0;
			GetNumber( pjvUi, pjcContainer, _DEC_S_70A1EA5F_Version, dVersion );

			MX_WINDOW wTmp;
			if ( LoadWindow( pjcContainer->GetMemberByName( (*pjvUi), _DEC_S_1F1A625A_Main ), pjcContainer, wTmp ) ) { wMain = std::move( wTmp ); }
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvHex = pjcContainer->GetMemberByName( (*pjvUi), _DEC_S_BE50D00D_HexEditor );
			if ( pjvHex && pjvHex->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { pjvHex = nullptr; }
			wTmp = MX_WINDOW();
			if ( LoadWindow( pjvHex, pjcContainer, wTmp ) ) { wHexEditor = std::move( wTmp ); }

			const lson::CJsonContainer::LSON_JSON_VALUE * pjvHexParent = (dVersion >= 2.0) ? pjvHex : pjvUi;
			std::vector<CSecureWString> vTmp;
			if ( LoadStrings( pjvHexParent, pjcContainer, _DEC_S_CB92E9AC_RecentFiles, vTmp, MX_MAX_RECENT_FILES ) ) { vRecentFiles = std::move( vTmp ); }

			CInspector::MX_SETTINGS sTmp;
			if ( pjvHexParent && LoadInspector( pjcContainer->GetMemberByName( (*pjvHexParent), _DEC_S_F02CD328_Inspector ), pjcContainer, sTmp ) ) {
				sInspector = std::move( sTmp );
				bHaveInspector = true;
			}

			if ( dVersion >= 2.0 ) {
				vTmp.clear();
				if ( LoadStrings( pjvUi, pjcContainer, _DEC_S_CB92E9AC_RecentFiles, vTmp, MX_MAX_HISTORY ) ) { _oOptions.vProcessHistory = std::move( vTmp ); }
			}
			LoadSymbols( pjvUi, pjcContainer );

			if ( pjvHex && dVersion >= 2.0 ) {
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvOptions = pjcContainer->GetMemberByName( (*pjvHex), _DEC_S_1F88C31B_Options );
				if ( pjvOptions && pjvOptions->vtType == lson::CJsonContainer::LSON_VT_OBJECT ) {
					auto & heHex = _oOptions.heHexEditorOptions;
					const lson::CJsonContainer::LSON_JSON_VALUE * pjvDir = pjcContainer->GetMemberByName( (*pjvOptions), _DEC_S_21568D72_LastDirectory );
					std::wstring wsDir;
					if ( pjvDir && GetString( (*pjvDir), pjcContainer, wsDir ) ) { heHex.wsLastOpenFileDirectory = CSecureWString( wsDir ); }
					vTmp.clear();
					if ( LoadStrings( pjvOptions, pjcContainer, _DEC_S_E706D6B9_GoToHistory, vTmp, MX_MAX_HISTORY ) ) { heHex.vGoToHistory = std::move( vTmp ); }
					vTmp.clear();
					if ( LoadStrings( pjvOptions, pjcContainer, _DEC_S_360F9DAB_LineSpacingHistory, vTmp, MX_MAX_HISTORY ) ) { heHex.vLineSpacingHistory = std::move( vTmp ); }
					vTmp.clear();
					if ( LoadStrings( pjvOptions, pjcContainer, _DEC_S_656D8F45_LineWidthHistory, vTmp, MX_MAX_HISTORY ) ) { heHex.vLineWidthHistory = std::move( vTmp ); }
					vTmp.clear();
					if ( LoadStrings( pjvOptions, pjcContainer, _DEC_S_4E2F59E0_GroupWidthHistory, vTmp, MX_MAX_HISTORY ) ) { heHex.vGroupWidthHistory = std::move( vTmp ); }
					vTmp.clear();
					if ( LoadStrings( pjvOptions, pjcContainer, _DEC_S_68683655_DivisionLinesHistory, vTmp, MX_MAX_HISTORY ) ) { heHex.vDivisionLinesHistory = std::move( vTmp ); }
					vTmp.clear();
					if ( LoadStrings( pjvOptions, pjcContainer, _DEC_S_BB928377_DivisionOffsetHistory, vTmp, MX_MAX_HISTORY ) ) { heHex.vDivisionOffsetHistory = std::move( vTmp ); }
					double dFmt = 0.0;
					if ( GetNumber( pjvOptions, pjcContainer, _DEC_S_8AEE46C0_StatusPositionFormat, dFmt ) && dFmt >= 0.0 && dFmt < 7.0 ) { heHex.ui32StatusPosFmt = uint32_t( dFmt ); }
					if ( GetNumber( pjvOptions, pjcContainer, _DEC_S_1F9500B3_StatusSizeFormat, dFmt ) && dFmt >= 0.0 && dFmt < 7.0 ) { heHex.ui32StatusSizeFmt = uint32_t( dFmt ); }
					GetBool( pjvOptions, pjcContainer, _DEC_S_D946436A_StatusSizeCommas, heHex.bStatusSizeCommas );
					if ( GetNumber( pjvOptions, pjcContainer, _DEC_S_D3CA7259_StatusSelectionFormat, dFmt ) && dFmt >= 0.0 && dFmt < 7.0 ) { heHex.ui32StatusSelFmt = uint32_t( dFmt ); }
					if ( GetNumber( pjvOptions, pjcContainer, _DEC_S_66AFB78D_StatusValueFormat, dFmt ) && dFmt >= 0.0 && dFmt < 5.0 ) { heHex.ui32StatusValueFmt = uint32_t( dFmt ); }
				}

				MX_HEX_SETTINGS hsTmp;
				if ( LoadHexSettings( pjcContainer->GetMemberByName( (*pjvHex), _DEC_S_1C33C293_Settings ), pjcContainer, hsTmp ) ) { hsHexSettings = std::move( hsTmp ); }

				std::vector<MX_FILE_BOOKMARKS> vBookmarksTmp;
				if ( LoadFileBookmarks( pjcContainer->GetMemberByName( (*pjvHex), _DEC_S_FA2343E3_Bookmarks ), pjcContainer, vBookmarksTmp ) ) { vFileBookmarks = std::move( vBookmarksTmp ); }
			}
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Captures the state of a window: its position, the arrangement of its splitter, and which of its dockables are open, docked,
	 *	or floating (and where).
	 *
	 * \param _pwWindow The window.
	 * \param _pmsSplitter Its splitter, or nullptr.
	 * \param _vDockables The dockables the window can have.
	 * \param _wWindow Receives the state.
	 **/
	void CUiState::CaptureWindow( lsw::CWidget * _pwWindow, const lsw::CMultiSplitter * _pmsSplitter,
		const std::vector<MX_KNOWN_DOCKABLE> &_vDockables, MX_WINDOW &_wWindow ) {
		if ( !_pwWindow || !_pwWindow->Wnd() ) { return; }
		try {
			MX_WINDOW wNew;
			WINDOWPLACEMENT wpPlacement = { sizeof( wpPlacement ) };
			if ( !::GetWindowPlacement( _pwWindow->Wnd(), &wpPlacement ) ) { return; }
			wNew.rNormal = wpPlacement.rcNormalPosition;
			wNew.bMaximized = wpPlacement.showCmd == SW_SHOWMAXIMIZED || ::IsZoomed( _pwWindow->Wnd() ) ||
				(::IsIconic( _pwWindow->Wnd() ) && (wpPlacement.flags & WPF_RESTORETOMAXIMIZED));
			if ( _pmsSplitter ) {
				_pmsSplitter->GetLayout( wNew.lnLayout );
				wNew.bHasLayout = true;
			}
			for ( const auto & kdThis : _vDockables ) {
				MX_DOCKABLE dThis;
				dThis.wId = kdThis.first;
				dThis.bOpen = kdThis.second && kdThis.second->Wnd();
				if ( dThis.bOpen ) {
					dThis.bFloating = kdThis.second->DockedInto() == nullptr;
					if ( dThis.bFloating ) { ::GetWindowRect( kdThis.second->Wnd(), &dThis.rWindow ); }
				}
				wNew.vDockables.push_back( dThis );
			}
			wNew.bValid = true;
			_wWindow = std::move( wNew );
		}
		catch ( ... ) {}
	}

	/**
	 * Moves a window to its saved position (if the position is still on a monitor).  A window that was maximized is maximized
	 *	once it is shown.
	 *
	 * \param _pwWindow The window.
	 * \param _wWindow The saved state.
	 **/
	void CUiState::RestorePlacement( lsw::CWidget * _pwWindow, const MX_WINDOW &_wWindow ) {
		if ( !_pwWindow || !_pwWindow->Wnd() || !_wWindow.bValid || !IsOnScreen( _wWindow.rNormal ) ) { return; }
		WINDOWPLACEMENT wpPlacement = { sizeof( wpPlacement ) };
		if ( !::GetWindowPlacement( _pwWindow->Wnd(), &wpPlacement ) ) { return; }
		wpPlacement.rcNormalPosition = _wWindow.rNormal;
		wpPlacement.flags = 0;
		wpPlacement.showCmd = ::IsWindowVisible( _pwWindow->Wnd() ) ? SW_SHOWNORMAL : SW_HIDE;
		::SetWindowPlacement( _pwWindow->Wnd(), &wpPlacement );
		if ( _wWindow.bMaximized ) { ::PostMessageW( _pwWindow->Wnd(), WM_SYSCOMMAND, SC_MAXIMIZE, 0 ); }
	}

	/**
	 * Rearranges a window's splitter and dockables as saved.  The dockables that should be open must already exist.
	 *
	 * \param _pmsSplitter The splitter.
	 * \param _wWindow The saved state.
	 * \param _vFixed Widgets docked in the splitter that are not dockables (such as the main view).
	 * \param _vDockables The dockables the window can have.
	 **/
	void CUiState::RestoreLayout( lsw::CMultiSplitter * _pmsSplitter, const MX_WINDOW &_wWindow,
		const std::vector<lsw::CWidget *> &_vFixed, const std::vector<MX_KNOWN_DOCKABLE> &_vDockables ) {
		if ( !_wWindow.bValid ) { return; }
		try {
			if ( _pmsSplitter && _wWindow.bHasLayout ) {
				std::vector<lsw::CWidget *> vWidgets = _vFixed;
				for ( const auto & kdThis : _vDockables ) {
					if ( kdThis.second ) { vWidgets.push_back( kdThis.second ); }
				}
				_pmsSplitter->SetLayout( _wWindow.lnLayout, vWidgets );
			}
			for ( const auto & kdThis : _vDockables ) {
				if ( !kdThis.second || !kdThis.second->Wnd() ) { continue; }
				const MX_DOCKABLE * pdSaved = _wWindow.Dockable( kdThis.first );
				if ( !pdSaved || !pdSaved->bFloating ) { continue; }
				kdThis.second->Float( IsOnScreen( pdSaved->rWindow ) ? &pdSaved->rWindow : nullptr );
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Saves a window.
	 *
	 * \param _wWindow The window.
	 * \param _sName The name of the JSON member.
	 * \param _peParent The JSON object to which to add it.
	 **/
	void CUiState::SaveWindow( const MX_WINDOW &_wWindow, const std::string &_sName, lson::CJson::LSON_ELEMENT * _peParent ) {
		SaveWindowFields( _wWindow, MX_AddContainer( _peParent, _sName, false ) );
	}

	/**
	 * Adds the members of a window to a JSON object.
	 *
	 * \param _wWindow The window.
	 * \param _peWindow The JSON object.
	 **/
	void CUiState::SaveWindowFields( const MX_WINDOW &_wWindow, lson::CJson::LSON_ELEMENT * _peWindow ) {
		lson::CJson::LSON_ELEMENT * peWindow = _peWindow;
		SaveRect( _wWindow.rNormal, peWindow );
		MX_JSON_BOOL( _DEC_S_09564C55_Maximized, _wWindow.bMaximized, peWindow );
		if ( _wWindow.bHasLayout ) { SaveNode( _wWindow.lnLayout, _DEC_S_3D966ED4_Layout, peWindow ); }
		lson::CJson::LSON_ELEMENT * peDockables = MX_AddContainer( peWindow, _DEC_S_11E7B106_Dockables, true );
		for ( size_t I = 0; I < _wWindow.vDockables.size(); ++I ) {
			const MX_DOCKABLE & dThis = _wWindow.vDockables[I];
			lson::CJson::LSON_ELEMENT * peDockable = MX_AddContainer( peDockables, std::to_string( I ), false );
			MX_JSON_NUMBER( _DEC_S_2ABD43F2_Id, dThis.wId, peDockable );
			MX_JSON_BOOL( _DEC_S_04422C9A_Open, dThis.bOpen, peDockable );
			MX_JSON_BOOL( _DEC_S_10C5A456_Floating, dThis.bFloating, peDockable );
			if ( dThis.bFloating ) { SaveRect( dThis.rWindow, peDockable ); }
		}
	}

	/**
	 * Saves a node of the arrangement of a splitter.
	 *
	 * \param _lnNode The node.
	 * \param _sName The name of the JSON member.
	 * \param _peParent The JSON object or array to which to add it.
	 **/
	void CUiState::SaveNode( const lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE &_lnNode, const std::string &_sName,
		lson::CJson::LSON_ELEMENT * _peParent ) {
		lson::CJson::LSON_ELEMENT * peNode = MX_AddContainer( _peParent, _sName, false );
		MX_JSON_BOOL( _DEC_S_251A0E1E_Layer, _lnNode.bLayer, peNode );
		MX_JSON_NUMBER( _DEC_S_214E7FC9_Dist, _lnNode.iDist, peNode );
		MX_JSON_BOOL( _DEC_S_49BB6296_Far, _lnNode.bLockToFar, peNode );
		if ( _lnNode.bLayer ) {
			MX_JSON_NUMBER( _DEC_S_7034B515_Split, _lnNode.stSplitType, peNode );
			lson::CJson::LSON_ELEMENT * peChildren = MX_AddContainer( peNode, _DEC_S_58E1D3EC_Children, true );
			for ( size_t I = 0; I < _lnNode.vChildren.size(); ++I ) {
				SaveNode( _lnNode.vChildren[I], std::to_string( I ), peChildren );
			}
		}
		else {
			lson::CJson::LSON_ELEMENT * peWidgets = MX_AddContainer( peNode, _DEC_S_52E5DD5D_Widgets, true );
			for ( size_t I = 0; I < _lnNode.vWidgets.size(); ++I ) {
				peWidgets->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateNumberElement( std::to_string( I ), static_cast<double>(_lnNode.vWidgets[I]), (*peWidgets->vObjectMembers.back()) );
			}
			MX_JSON_NUMBER( _DEC_S_61DFDDD0_Selected, _lnNode.sSelected, peNode );
		}
	}

	/**
	 * Saves a list of strings as an array.
	 *
	 * \param _vList The strings.
	 * \param _sName The name of the JSON member.
	 * \param _peParent The JSON object to which to add it.
	 **/
	void CUiState::SaveStrings( const std::vector<CSecureWString> &_vList, const std::string &_sName, lson::CJson::LSON_ELEMENT * _peParent ) {
		lson::CJson::LSON_ELEMENT * peList = MX_AddContainer( _peParent, _sName, true );
		for ( size_t I = 0; I < _vList.size(); ++I ) {
			MX_AddString( peList, std::to_string( I ), std::wstring( _vList[I].c_str() ) );
		}
	}

	/**
	 * Saves a font of the Hex Editor.
	 *
	 * \param _sfFont The font.
	 * \param _sName The name of the JSON member.
	 * \param _peParent The JSON object to which to add it.
	 **/
	void CUiState::SaveFont( const MX_SAVED_FONT &_sfFont, const std::string &_sName, lson::CJson::LSON_ELEMENT * _peParent ) {
		if ( !_sfFont.bValid ) { return; }
		lson::CJson::LSON_ELEMENT * peFont = MX_AddContainer( _peParent, _sName, false );
		MX_AddString( peFont, _DEC_S_A526D459_Face, _sfFont.wsFace );
		MX_JSON_NUMBER( _DEC_S_CBA49294_PointSize, _sfFont.i32PointSize, peFont );
		MX_JSON_NUMBER( _DEC_S_00615077_Weight, _sfFont.i32Weight, peFont );
		MX_JSON_BOOL( _DEC_S_3714FE26_Italic, _sfFont.ui8Italic != 0, peFont );
		MX_JSON_BOOL( _DEC_S_4F2F8C44_Underline, _sfFont.ui8Underline != 0, peFont );
		MX_JSON_BOOL( _DEC_S_4D3CDAE1_StrikeOut, _sfFont.ui8StrikeOut != 0, peFont );
		MX_JSON_NUMBER( _DEC_S_4854B169_CharSet, _sfFont.ui8CharSet, peFont );
		MX_JSON_NUMBER( _DEC_S_B30F328C_Quality, _sfFont.ui8Quality, peFont );
		MX_JSON_NUMBER( _DEC_S_3365242F_PitchAndFamily, _sfFont.ui8PitchAndFamily, peFont );
	}

	/**
	 * Saves the fonts, colors, and view settings of the Hex Editor.
	 *
	 * \param _hsSettings The settings.
	 * \param _peParent The JSON object to which to add them.
	 **/
	void CUiState::SaveHexSettings( const MX_HEX_SETTINGS &_hsSettings, lson::CJson::LSON_ELEMENT * _peParent ) {
		SaveFont( _hsSettings.sfFixedRowFont, _DEC_S_7F21D23A_FixedRowFont, _peParent );
		SaveFont( _hsSettings.sfTextViewFont, _DEC_S_E2B4E362_TextViewFont, _peParent );

		lson::CJson::LSON_ELEMENT * peColors = MX_AddContainer( _peParent, _DEC_S_C512C6A9_Colors, true );
		for ( size_t I = 0; I < _hsSettings.vColors.size(); ++I ) {
			lson::CJson::LSON_ELEMENT * peColor = MX_AddContainer( peColors, std::to_string( I ), false );
			MX_AddString( peColor, _DEC_S_FE11D138_Name, _hsSettings.vColors[I].wsName );
			MX_JSON_NUMBER( _DEC_S_FC61DA43_Fore, _hsSettings.vColors[I].crFore, peColor );
			MX_JSON_NUMBER( _DEC_S_CDFC6E09_Back, _hsSettings.vColors[I].crBack, peColor );
		}

		lson::CJson::LSON_ELEMENT * peStyles = MX_AddContainer( _peParent, _DEC_S_B1F6FFC3_Styles, true );
		for ( size_t I = 0; I < _hsSettings.vStyles.size(); ++I ) {
			lson::CJson::LSON_ELEMENT * peStyle = MX_AddContainer( peStyles, std::to_string( I ), false );
			for ( const auto & svThis : _hsSettings.vStyles[I] ) {
				MX_JSON_NUMBER( svThis.first, svThis.second, peStyle );
			}
		}
	}

	/**
	 * Saves the Inspector settings.
	 *
	 * \param _sSettings The settings.
	 * \param _peParent The JSON object to which to add them.
	 **/
	void CUiState::SaveInspector( const CInspector::MX_SETTINGS &_sSettings, lson::CJson::LSON_ELEMENT * _peParent ) {
		lson::CJson::LSON_ELEMENT * peRows = MX_AddContainer( _peParent, _DEC_S_AAB95B9F_Rows, true );
		for ( size_t I = 0; I < _sSettings.vRows.size(); ++I ) {
			lson::CJson::LSON_ELEMENT * peRow = MX_AddContainer( peRows, std::to_string( I ), false );
			MX_JSON_NUMBER( _DEC_S_2CECF817_Type, _sSettings.vRows[I].itType, peRow );
			MX_JSON_BOOL( _DEC_S_CEFCB299_Shown, _sSettings.vRows[I].bShown, peRow );
		}
		MX_JSON_NUMBER( _DEC_S_D91677E9_Format, _sSettings.nfFormat, _peParent );
		MX_AddString( _peParent, _DEC_S_A6837029_DateFormat, _sSettings.wsDateFormat );
		MX_AddString( _peParent, _DEC_S_590179D9_TimeFormat, _sSettings.wsTimeFormat );
		MX_JSON_BOOL( _DEC_S_70B4D80A_AllowDocking, _sSettings.bAllowDocking, _peParent );
	}

	/**
	 * Loads a window.
	 *
	 * \param _pjvWindow The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _wWindow Receives the window.
	 * \return Returns true if the window was loaded.
	 **/
	bool CUiState::LoadWindow( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvWindow, lson::CJsonContainer * _pjcContainer,
		MX_WINDOW &_wWindow ) {
		if ( !_pjvWindow || _pjvWindow->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }
		_wWindow = MX_WINDOW();
		if ( !LoadRect( _pjvWindow, _pjcContainer, _wWindow.rNormal ) ) { return false; }
		GetBool( _pjvWindow, _pjcContainer, _DEC_S_09564C55_Maximized, _wWindow.bMaximized );
		_wWindow.bHasLayout = LoadNode( _pjcContainer->GetMemberByName( (*_pjvWindow), _DEC_S_3D966ED4_Layout ), _pjcContainer, _wWindow.lnLayout, 0 );

		const lson::CJsonContainer::LSON_JSON_VALUE * pjvDockables = _pjcContainer->GetMemberByName( (*_pjvWindow), _DEC_S_11E7B106_Dockables );
		if ( pjvDockables && pjvDockables->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
			for ( size_t I = 0; I < pjvDockables->vArray.size(); ++I ) {
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvDockable = &_pjcContainer->GetValue( pjvDockables->vArray[I] );
				if ( pjvDockable->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { continue; }
				MX_DOCKABLE dThis;
				double dId = 0.0;
				if ( !GetNumber( pjvDockable, _pjcContainer, _DEC_S_2ABD43F2_Id, dId ) || dId < 1.0 || dId > 65535.0 ) { continue; }
				dThis.wId = static_cast<WORD>(dId);
				GetBool( pjvDockable, _pjcContainer, _DEC_S_04422C9A_Open, dThis.bOpen );
				GetBool( pjvDockable, _pjcContainer, _DEC_S_10C5A456_Floating, dThis.bFloating );
				if ( dThis.bFloating && !LoadRect( pjvDockable, _pjcContainer, dThis.rWindow ) ) { dThis.rWindow = lsw::LSW_RECT( 0, 0, 0, 0 ); }
				_wWindow.vDockables.push_back( dThis );
			}
		}
		_wWindow.bValid = true;
		return true;
	}

	/**
	 * Loads a node of the arrangement of a splitter.
	 *
	 * \param _pjvNode The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _lnNode Receives the node.
	 * \param _sDepth How deep the node is (deeply nested data is refused).
	 * \return Returns true if the node was loaded.
	 **/
	bool CUiState::LoadNode( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvNode, lson::CJsonContainer * _pjcContainer,
		lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE &_lnNode, size_t _sDepth ) {
		if ( !_pjvNode || _pjvNode->vtType != lson::CJsonContainer::LSON_VT_OBJECT || _sDepth > MX_UI_MAX_DEPTH ) { return false; }
		_lnNode = lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE();
		GetBool( _pjvNode, _pjcContainer, _DEC_S_251A0E1E_Layer, _lnNode.bLayer );
		double dVal = 0.0;
		if ( GetNumber( _pjvNode, _pjcContainer, _DEC_S_214E7FC9_Dist, dVal ) ) { _lnNode.iDist = static_cast<INT>(std::clamp( dVal, 0.0, 100000.0 )); }
		GetBool( _pjvNode, _pjcContainer, _DEC_S_49BB6296_Far, _lnNode.bLockToFar );
		if ( _lnNode.bLayer ) {
			if ( GetNumber( _pjvNode, _pjcContainer, _DEC_S_7034B515_Split, dVal ) ) {
				_lnNode.stSplitType = (dVal == static_cast<double>(lsw::CMultiSplitter::LSW_ST_HOR)) ? lsw::CMultiSplitter::LSW_ST_HOR : lsw::CMultiSplitter::LSW_ST_VER;
			}
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvChildren = _pjcContainer->GetMemberByName( (*_pjvNode), _DEC_S_58E1D3EC_Children );
			if ( !pjvChildren || pjvChildren->vtType != lson::CJsonContainer::LSON_VT_ARRAY ) { return false; }
			for ( size_t I = 0; I < pjvChildren->vArray.size(); ++I ) {
				lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE lnChild;
				if ( LoadNode( &_pjcContainer->GetValue( pjvChildren->vArray[I] ), _pjcContainer, lnChild, _sDepth + 1 ) ) {
					_lnNode.vChildren.push_back( std::move( lnChild ) );
				}
			}
			return _lnNode.vChildren.size() != 0;
		}
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvWidgets = _pjcContainer->GetMemberByName( (*_pjvNode), _DEC_S_52E5DD5D_Widgets );
		if ( !pjvWidgets || pjvWidgets->vtType != lson::CJsonContainer::LSON_VT_ARRAY ) { return false; }
		for ( size_t I = 0; I < pjvWidgets->vArray.size(); ++I ) {
			const lson::CJsonContainer::LSON_JSON_VALUE & jvId = _pjcContainer->GetValue( pjvWidgets->vArray[I] );
			if ( jvId.vtType == lson::CJsonContainer::LSON_VT_DECIMAL && jvId.u.dDecimal >= 1.0 && jvId.u.dDecimal <= 65535.0 ) {
				_lnNode.vWidgets.push_back( static_cast<WORD>(jvId.u.dDecimal) );
			}
		}
		if ( GetNumber( _pjvNode, _pjcContainer, _DEC_S_61DFDDD0_Selected, dVal ) && dVal >= 0.0 && dVal < 65536.0 ) { _lnNode.sSelected = static_cast<size_t>(dVal); }
		return _lnNode.vWidgets.size() != 0;
	}

	/**
	 * Loads the Inspector settings.
	 *
	 * \param _pjvInspector The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _sSettings Receives the settings.
	 * \return Returns true if the settings were loaded.
	 **/
	bool CUiState::LoadInspector( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvInspector, lson::CJsonContainer * _pjcContainer,
		CInspector::MX_SETTINGS &_sSettings ) {
		if ( !_pjvInspector || _pjvInspector->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }
		CInspector::DefaultSettings( _sSettings );
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvRows = _pjcContainer->GetMemberByName( (*_pjvInspector), _DEC_S_AAB95B9F_Rows );
		if ( pjvRows && pjvRows->vtType == lson::CJsonContainer::LSON_VT_ARRAY && pjvRows->vArray.size() ) {
			_sSettings.vRows.clear();
			for ( size_t I = 0; I < pjvRows->vArray.size(); ++I ) {
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvRow = &_pjcContainer->GetValue( pjvRows->vArray[I] );
				if ( pjvRow->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { continue; }
				double dType = -1.0;
				if ( !GetNumber( pjvRow, _pjcContainer, _DEC_S_2CECF817_Type, dType ) || dType < 0.0 || dType >= static_cast<double>(CInspector::MX_IT_TOTAL) ) { continue; }
				CInspector::MX_ROW_SETTING rsRow;
				rsRow.itType = static_cast<CInspector::MX_INSPECTOR_TYPE>(static_cast<uint32_t>(dType));
				GetBool( pjvRow, _pjcContainer, _DEC_S_CEFCB299_Shown, rsRow.bShown );
				_sSettings.vRows.push_back( rsRow );
			}
		}
		// Types missing from the file (added later) are put in.
		CInspector::FixSettings( _sSettings );
		double dVal = 0.0;
		if ( GetNumber( _pjvInspector, _pjcContainer, _DEC_S_D91677E9_Format, dVal ) && dVal >= 0.0 && dVal <= static_cast<double>(CInspector::MX_NF_BINARY) ) {
			_sSettings.nfFormat = static_cast<CInspector::MX_NUMBER_FORMAT>(static_cast<uint32_t>(dVal));
		}
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvText = _pjcContainer->GetMemberByName( (*_pjvInspector), _DEC_S_A6837029_DateFormat );
		if ( pjvText ) { GetString( (*pjvText), _pjcContainer, _sSettings.wsDateFormat ); }
		pjvText = _pjcContainer->GetMemberByName( (*_pjvInspector), _DEC_S_590179D9_TimeFormat );
		if ( pjvText ) { GetString( (*pjvText), _pjcContainer, _sSettings.wsTimeFormat ); }
		GetBool( _pjvInspector, _pjcContainer, _DEC_S_70B4D80A_AllowDocking, _sSettings.bAllowDocking );
		return true;
	}

	/**
	 * Loads a list of strings from an array member of a JSON object.  Empty strings are skipped.
	 *
	 * \param _pjvObject The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _sName The name of the member.
	 * \param _vList Receives the strings.
	 * \param _sMax The most strings read.
	 * \return Returns true if the member is an array.
	 **/
	bool CUiState::LoadStrings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
		const std::string &_sName, std::vector<CSecureWString> &_vList, size_t _sMax ) {
		if ( !_pjvObject || _pjvObject->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvList = _pjcContainer->GetMemberByName( (*_pjvObject), _sName );
		if ( !pjvList || pjvList->vtType != lson::CJsonContainer::LSON_VT_ARRAY ) { return false; }
		_vList.clear();
		for ( size_t I = 0; I < pjvList->vArray.size() && _vList.size() < _sMax; ++I ) {
			std::wstring wsThis;
			if ( GetString( _pjcContainer->GetValue( pjvList->vArray[I] ), _pjcContainer, wsThis ) && wsThis.size() ) {
				_vList.push_back( CSecureWString( wsThis ) );
			}
		}
		return true;
	}

	/**
	 * Saves the settings of the symbol service.
	 *
	 * \param _peParent The JSON object to which to add them.
	 **/
	void CUiState::SaveSymbols( lson::CJson::LSON_ELEMENT * _peParent ) {
		const CSymbolManager::MX_SETTINGS & sSet = CSymbolManager::Instance().Settings();
		lson::CJson::LSON_ELEMENT * peSym = MX_AddContainer( _peParent, _DEC_S_103E7419_Symbols, false );
		std::vector<CSecureWString> vList;
		for ( auto & aPath : sSet.vSearchPaths ) { vList.push_back( CSecureWString( aPath ) ); }
		SaveStrings( vList, _DEC_S_CAD843B0_SearchPaths, peSym );
		vList.clear();
		for ( auto & aServer : sSet.vServers ) { vList.push_back( CSecureWString( aServer ) ); }
		SaveStrings( vList, _DEC_S_8037CC6B_Servers, peSym );
		MX_AddString( peSym, _DEC_S_B98CFE9D_CacheDir, sSet.wsCacheDir );
		MX_AddString( peSym, _DEC_S_48CE2B56_PrivateServer, sSet.wsPrivateServer );
		MX_JSON_BOOL( _DEC_S_07CDED73_MicrosoftServer, sSet.bMicrosoftServer, peSym );
		MX_JSON_BOOL( _DEC_S_11E4D9E2_AutoLoad, sSet.bAutoLoad, peSym );
		MX_JSON_BOOL( _DEC_S_17A0DFAE_Offline, sSet.bOffline, peSym );
		MX_JSON_NUMBER( _DEC_S_D65D63DD_CacheLimitMb, sSet.ui32CacheLimitMb, peSym );
		MX_JSON_NUMBER( _DEC_S_BFD37581_TimeoutSec, sSet.ui32TimeoutSec, peSym );
		MX_JSON_NUMBER( _DEC_S_F8EFC81B_ChecksumMode, sSet.ui32ChecksumMode, peSym );
	}

	/**
	 * Loads the settings of the symbol service.  Values that are missing keep their current values.
	 *
	 * \param _pjvParent The JSON object that holds the "Symbols" member.
	 * \param _pjcContainer The JSON container.
	 **/
	void CUiState::LoadSymbols( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvParent, lson::CJsonContainer * _pjcContainer ) {
		if ( !_pjvParent || _pjvParent->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return; }
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvSym = _pjcContainer->GetMemberByName( (*_pjvParent), _DEC_S_103E7419_Symbols );
		if ( !pjvSym || pjvSym->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return; }
		CSymbolManager::MX_SETTINGS & sSet = CSymbolManager::Instance().Settings();
		std::vector<CSecureWString> vList;
		if ( LoadStrings( pjvSym, _pjcContainer, _DEC_S_CAD843B0_SearchPaths, vList, 256 ) ) {
			sSet.vSearchPaths.clear();
			for ( auto & aPath : vList ) { sSet.vSearchPaths.push_back( std::wstring( aPath.c_str() ) ); }
		}
		vList.clear();
		if ( LoadStrings( pjvSym, _pjcContainer, _DEC_S_8037CC6B_Servers, vList, 256 ) ) {
			sSet.vServers.clear();
			for ( auto & aServer : vList ) { sSet.vServers.push_back( std::wstring( aServer.c_str() ) ); }
		}
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvText = _pjcContainer->GetMemberByName( (*pjvSym), _DEC_S_B98CFE9D_CacheDir );
		std::wstring wsText;
		if ( pjvText && GetString( (*pjvText), _pjcContainer, wsText ) ) { sSet.wsCacheDir = wsText; }
		pjvText = _pjcContainer->GetMemberByName( (*pjvSym), _DEC_S_48CE2B56_PrivateServer );
		wsText.clear();
		if ( pjvText && GetString( (*pjvText), _pjcContainer, wsText ) ) { sSet.wsPrivateServer = wsText; }
		GetBool( pjvSym, _pjcContainer, _DEC_S_07CDED73_MicrosoftServer, sSet.bMicrosoftServer );
		GetBool( pjvSym, _pjcContainer, _DEC_S_11E4D9E2_AutoLoad, sSet.bAutoLoad );
		GetBool( pjvSym, _pjcContainer, _DEC_S_17A0DFAE_Offline, sSet.bOffline );
		double dValue = 0.0;
		if ( GetNumber( pjvSym, _pjcContainer, _DEC_S_D65D63DD_CacheLimitMb, dValue ) && dValue >= 64.0 && dValue <= 1048576.0 ) { sSet.ui32CacheLimitMb = uint32_t( dValue ); }
		if ( GetNumber( pjvSym, _pjcContainer, _DEC_S_BFD37581_TimeoutSec, dValue ) && dValue >= 1.0 && dValue <= 600.0 ) { sSet.ui32TimeoutSec = uint32_t( dValue ); }
		if ( GetNumber( pjvSym, _pjcContainer, _DEC_S_F8EFC81B_ChecksumMode, dValue ) && dValue >= 0.0 && dValue <= 2.0 ) { sSet.ui32ChecksumMode = uint32_t( dValue ); }
	}

	/**
	 * Loads a font of the Hex Editor.
	 *
	 * \param _pjvFont The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _sfFont Receives the font.
	 * \return Returns true if the font was loaded.
	 **/
	bool CUiState::LoadFont( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvFont, lson::CJsonContainer * _pjcContainer,
		MX_SAVED_FONT &_sfFont ) {
		if ( !_pjvFont || _pjvFont->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }
		MX_SAVED_FONT sfTmp;
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvFace = _pjcContainer->GetMemberByName( (*_pjvFont), _DEC_S_A526D459_Face );
		if ( !pjvFace || !GetString( (*pjvFace), _pjcContainer, sfTmp.wsFace ) ) { return false; }
		if ( sfTmp.wsFace.empty() || sfTmp.wsFace.size() >= LF_FACESIZE || sfTmp.wsFace.find( L'\0' ) != std::wstring::npos ) { return false; }
		double dVal = 0.0;
		if ( !GetNumber( _pjvFont, _pjcContainer, _DEC_S_CBA49294_PointSize, dVal ) || dVal < 1.0 || dVal > 500.0 ) { return false; }
		sfTmp.i32PointSize = static_cast<int32_t>(dVal);
		if ( GetNumber( _pjvFont, _pjcContainer, _DEC_S_00615077_Weight, dVal ) ) { sfTmp.i32Weight = static_cast<int32_t>(std::clamp( dVal, 0.0, 1000.0 )); }
		bool bVal = false;
		if ( GetBool( _pjvFont, _pjcContainer, _DEC_S_3714FE26_Italic, bVal ) ) { sfTmp.ui8Italic = bVal ? TRUE : FALSE; }
		if ( GetBool( _pjvFont, _pjcContainer, _DEC_S_4F2F8C44_Underline, bVal ) ) { sfTmp.ui8Underline = bVal ? TRUE : FALSE; }
		if ( GetBool( _pjvFont, _pjcContainer, _DEC_S_4D3CDAE1_StrikeOut, bVal ) ) { sfTmp.ui8StrikeOut = bVal ? TRUE : FALSE; }
		if ( GetNumber( _pjvFont, _pjcContainer, _DEC_S_4854B169_CharSet, dVal ) ) { sfTmp.ui8CharSet = static_cast<uint8_t>(std::clamp( dVal, 0.0, 255.0 )); }
		if ( GetNumber( _pjvFont, _pjcContainer, _DEC_S_B30F328C_Quality, dVal ) ) { sfTmp.ui8Quality = static_cast<uint8_t>(std::clamp( dVal, 0.0, 255.0 )); }
		if ( GetNumber( _pjvFont, _pjcContainer, _DEC_S_3365242F_PitchAndFamily, dVal ) ) { sfTmp.ui8PitchAndFamily = static_cast<uint8_t>(std::clamp( dVal, 0.0, 255.0 )); }
		sfTmp.bValid = true;
		_sfFont = std::move( sfTmp );
		return true;
	}

	/**
	 * Loads the fonts, colors, and view settings of the Hex Editor.
	 *
	 * \param _pjvSettings The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _hsSettings Receives the settings.
	 * \return Returns true if the settings were loaded.
	 **/
	bool CUiState::LoadHexSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvSettings, lson::CJsonContainer * _pjcContainer,
		MX_HEX_SETTINGS &_hsSettings ) {
		if ( !_pjvSettings || _pjvSettings->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return false; }
		MX_HEX_SETTINGS hsTmp;
		LoadFont( _pjcContainer->GetMemberByName( (*_pjvSettings), _DEC_S_7F21D23A_FixedRowFont ), _pjcContainer, hsTmp.sfFixedRowFont );
		LoadFont( _pjcContainer->GetMemberByName( (*_pjvSettings), _DEC_S_E2B4E362_TextViewFont ), _pjcContainer, hsTmp.sfTextViewFont );

		const lson::CJsonContainer::LSON_JSON_VALUE * pjvColors = _pjcContainer->GetMemberByName( (*_pjvSettings), _DEC_S_C512C6A9_Colors );
		if ( pjvColors && pjvColors->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
			for ( size_t I = 0; I < pjvColors->vArray.size() && hsTmp.vColors.size() < MX_UI_MAX_COLORS; ++I ) {
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvColor = &_pjcContainer->GetValue( pjvColors->vArray[I] );
				if ( pjvColor->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { continue; }
				MX_SAVED_COLOR scThis;
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvName = _pjcContainer->GetMemberByName( (*pjvColor), _DEC_S_FE11D138_Name );
				if ( !pjvName || !GetString( (*pjvName), _pjcContainer, scThis.wsName ) || scThis.wsName.empty() ) { continue; }
				double dFore = 0.0, dBack = 0.0;
				if ( !GetNumber( pjvColor, _pjcContainer, _DEC_S_FC61DA43_Fore, dFore ) || !GetNumber( pjvColor, _pjcContainer, _DEC_S_CDFC6E09_Back, dBack ) ) { continue; }
				if ( dFore < 0.0 || dFore > 4294967295.0 || dBack < 0.0 || dBack > 4294967295.0 ) { continue; }
				scThis.crFore = static_cast<COLORREF>(dFore);
				scThis.crBack = static_cast<COLORREF>(dBack);
				hsTmp.vColors.push_back( std::move( scThis ) );
			}
		}

		const lson::CJsonContainer::LSON_JSON_VALUE * pjvStyles = _pjcContainer->GetMemberByName( (*_pjvSettings), _DEC_S_B1F6FFC3_Styles );
		if ( pjvStyles && pjvStyles->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
			for ( size_t I = 0; I < pjvStyles->vArray.size() && I < MX_UI_MAX_STYLES; ++I ) {
				hsTmp.vStyles.push_back( std::vector<MX_SAVED_VALUE>() );
				const lson::CJsonContainer::LSON_JSON_VALUE & jvStyle = _pjcContainer->GetValue( pjvStyles->vArray[I] );
				if ( jvStyle.vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { continue; }
				for ( size_t J = 0; J < jvStyle.oObject.vMembers.size() && hsTmp.vStyles[I].size() < MX_UI_MAX_STYLE_VALUES; ++J ) {
					const lson::CJsonContainer::LSON_JSON_VALUE & jvVal = _pjcContainer->GetValue( jvStyle.oObject.vMembers[J].stValue );
					if ( jvVal.vtType != lson::CJsonContainer::LSON_VT_DECIMAL || !std::isfinite( jvVal.u.dDecimal ) ) { continue; }
					hsTmp.vStyles[I].push_back( MX_SAVED_VALUE( std::string( _pjcContainer->GetString( jvStyle.oObject.vMembers[J].stName ) ), jvVal.u.dDecimal ) );
				}
			}
		}
		hsTmp.bValid = true;
		_hsSettings = std::move( hsTmp );
		return true;
	}

	/**
	 * Saves the bookmarks of files.
	 *
	 * \param _vFiles The bookmarks of the files.
	 * \param _peParent The JSON object to which to add them.
	 **/
	void CUiState::SaveFileBookmarks( const std::vector<MX_FILE_BOOKMARKS> &_vFiles, lson::CJson::LSON_ELEMENT * _peParent ) {
		for ( size_t I = 0; I < _vFiles.size(); ++I ) {
			lson::CJson::LSON_ELEMENT * peFile = MX_AddContainer( _peParent, std::to_string( I ), false );
			MX_AddString( peFile, _DEC_S_AB662431_Path, _vFiles[I].wsPath );
			lson::CJson::LSON_ELEMENT * peList = MX_AddContainer( peFile, _DEC_S_E4FA5726_List, true );
			for ( size_t J = 0; J < _vFiles[I].vBookmarks.size(); ++J ) {
				const CBookmarks::MX_BOOKMARK & bThis = _vFiles[I].vBookmarks[J];
				lson::CJson::LSON_ELEMENT * peMark = MX_AddContainer( peList, std::to_string( J ), false );
				MX_AddString( peMark, _DEC_S_FE11D138_Name, std::wstring( bThis.swsName.c_str() ) );
				MX_AddString( peMark, _DEC_S_5EB87A8B_Start, std::to_wstring( bThis.ui64Start ) );
				MX_AddString( peMark, _DEC_S_57F28B54_Size, std::to_wstring( bThis.ui64Size ) );
				MX_JSON_NUMBER( _DEC_S_DC7D620E_DataType, bThis.ui32Type, peMark );
				MX_JSON_NUMBER( _DEC_S_60CDC1B3_Array, bThis.ui32ArraySize, peMark );
				MX_JSON_BOOL( _DEC_S_ACD51655_MoveWithCursor, bThis.bMoveWithCursor, peMark );
				MX_JSON_BOOL( _DEC_S_7D5850DC_CustomColor, bThis.bCustomColor, peMark );
				MX_JSON_NUMBER( _DEC_S_FC61DA43_Fore, bThis.crFore, peMark );
				MX_JSON_NUMBER( _DEC_S_CDFC6E09_Back, bThis.crBack, peMark );
				MX_JSON_BOOL( _DEC_S_CBE12265_BigEndian, bThis.bBigEndian, peMark );
			}
		}
	}

	/**
	 * Loads the bookmarks of files.
	 *
	 * \param _pjvArray The JSON array.
	 * \param _pjcContainer The JSON container.
	 * \param _vFiles Receives the bookmarks of the files.
	 * \return Returns true if the array was read.
	 **/
	bool CUiState::LoadFileBookmarks( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvArray, lson::CJsonContainer * _pjcContainer,
		std::vector<MX_FILE_BOOKMARKS> &_vFiles ) {
		if ( !_pjvArray || _pjvArray->vtType != lson::CJsonContainer::LSON_VT_ARRAY ) { return false; }
		std::vector<MX_FILE_BOOKMARKS> vTmp;
		for ( size_t I = 0; I < _pjvArray->vArray.size() && vTmp.size() < MX_MAX_BOOKMARK_FILES; ++I ) {
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvFile = &_pjcContainer->GetValue( _pjvArray->vArray[I] );
			if ( pjvFile->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { continue; }
			MX_FILE_BOOKMARKS fbFile;
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvPath = _pjcContainer->GetMemberByName( (*pjvFile), _DEC_S_AB662431_Path );
			if ( !pjvPath || !GetString( (*pjvPath), _pjcContainer, fbFile.wsPath ) || fbFile.wsPath.empty() ) { continue; }
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvList = _pjcContainer->GetMemberByName( (*pjvFile), _DEC_S_E4FA5726_List );
			if ( !pjvList || pjvList->vtType != lson::CJsonContainer::LSON_VT_ARRAY ) { continue; }
			for ( size_t J = 0; J < pjvList->vArray.size() && fbFile.vBookmarks.size() < MX_MAX_BOOKMARKS; ++J ) {
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvMark = &_pjcContainer->GetValue( pjvList->vArray[J] );
				if ( pjvMark->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { continue; }
				CBookmarks::MX_BOOKMARK bMark;
				if ( !GetU64String( pjvMark, _pjcContainer, _DEC_S_5EB87A8B_Start, bMark.ui64Start ) ) { continue; }
				if ( !GetU64String( pjvMark, _pjcContainer, _DEC_S_57F28B54_Size, bMark.ui64Size ) || !bMark.ui64Size ) { continue; }
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvName = _pjcContainer->GetMemberByName( (*pjvMark), _DEC_S_FE11D138_Name );
				std::wstring wsName;
				if ( pjvName && GetString( (*pjvName), _pjcContainer, wsName ) ) { bMark.swsName = CSecureWString( wsName ); }
				double dVal = 0.0;
				if ( GetNumber( pjvMark, _pjcContainer, _DEC_S_DC7D620E_DataType, dVal ) ) {
					if ( dVal >= 0.0 && dVal < 4294967296.0 && CBookmarks::ValidType( uint32_t( dVal ) ) ) { bMark.ui32Type = uint32_t( dVal ); }
				}
				else if ( GetNumber( pjvMark, _pjcContainer, _DEC_S_2CECF817_Type, dVal ) && dVal >= 0.0 && dVal < 10.0 ) {
					static const CUtilities::MX_DATA_TYPES dtOld[] = {
						CUtilities::MX_DT_UINT8, CUtilities::MX_DT_INT8, CUtilities::MX_DT_UINT16, CUtilities::MX_DT_INT16, CUtilities::MX_DT_UINT32,
						CUtilities::MX_DT_INT32, CUtilities::MX_DT_UINT64, CUtilities::MX_DT_INT64, CUtilities::MX_DT_FLOAT, CUtilities::MX_DT_DOUBLE,
					};
					bMark.ui32Type = uint32_t( dtOld[size_t( dVal )] );
				}
				if ( GetNumber( pjvMark, _pjcContainer, _DEC_S_60CDC1B3_Array, dVal ) && dVal >= 0.0 && dVal <= 2147483647.0 ) { bMark.ui32ArraySize = uint32_t( dVal ); }
				if ( GetNumber( pjvMark, _pjcContainer, _DEC_S_FC61DA43_Fore, dVal ) && dVal >= 0.0 && dVal <= 4294967295.0 ) { bMark.crFore = COLORREF( dVal ); }
				if ( GetNumber( pjvMark, _pjcContainer, _DEC_S_CDFC6E09_Back, dVal ) && dVal >= 0.0 && dVal <= 4294967295.0 ) { bMark.crBack = COLORREF( dVal ); }
				GetBool( pjvMark, _pjcContainer, _DEC_S_ACD51655_MoveWithCursor, bMark.bMoveWithCursor );
				GetBool( pjvMark, _pjcContainer, _DEC_S_7D5850DC_CustomColor, bMark.bCustomColor );
				GetBool( pjvMark, _pjcContainer, _DEC_S_CBE12265_BigEndian, bMark.bBigEndian );
				fbFile.vBookmarks.push_back( std::move( bMark ) );
			}
			if ( fbFile.vBookmarks.size() ) { vTmp.push_back( std::move( fbFile ) ); }
		}
		_vFiles = std::move( vTmp );
		return true;
	}

	/**
	 * Reads a member of a JSON object that holds an unsigned 64-bit number as a decimal string.
	 *
	 * \param _pjvObject The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _sName The name of the member.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the member is a valid number.
	 **/
	bool CUiState::GetU64String( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
		const std::string &_sName, uint64_t &_ui64Value ) {
		if ( !_pjvObject ) { return false; }
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal = _pjcContainer->GetMemberByName( (*_pjvObject), _sName );
		std::wstring wsText;
		if ( !pjvVal || !GetString( (*pjvVal), _pjcContainer, wsText ) || wsText.empty() || wsText.size() > 20 ) { return false; }
		uint64_t ui64Val = 0;
		for ( wchar_t wcThis : wsText ) {
			if ( wcThis < L'0' || wcThis > L'9' ) { return false; }
			const uint64_t ui64Digit = uint64_t( wcThis - L'0' );
			if ( ui64Val > (UINT64_MAX - ui64Digit) / 10 ) { return false; }
			ui64Val = ui64Val * 10 + ui64Digit;
		}
		_ui64Value = ui64Val;
		return true;
	}

	/**
	 * Reads a number member of a JSON object.
	 *
	 * \param _pjvObject The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _sName The name of the member.
	 * \param _dValue Receives the value.
	 * \return Returns true if the member is a number.
	 **/
	bool CUiState::GetNumber( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
		const std::string &_sName, double &_dValue ) {
		if ( !_pjvObject ) { return false; }
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal = _pjcContainer->GetMemberByName( (*_pjvObject), _sName );
		if ( !pjvVal || pjvVal->vtType != lson::CJsonContainer::LSON_VT_DECIMAL || !std::isfinite( pjvVal->u.dDecimal ) ) { return false; }
		_dValue = pjvVal->u.dDecimal;
		return true;
	}

	/**
	 * Reads a true/false member of a JSON object.
	 *
	 * \param _pjvObject The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _sName The name of the member.
	 * \param _bValue Receives the value.
	 * \return Returns true if the member is true or false.
	 **/
	bool CUiState::GetBool( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
		const std::string &_sName, bool &_bValue ) {
		if ( !_pjvObject ) { return false; }
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal = _pjcContainer->GetMemberByName( (*_pjvObject), _sName );
		if ( !pjvVal ) { return false; }
		if ( pjvVal->vtType == lson::CJsonContainer::LSON_VT_TRUE ) {
			_bValue = true;
			return true;
		}
		if ( pjvVal->vtType == lson::CJsonContainer::LSON_VT_FALSE ) {
			_bValue = false;
			return true;
		}
		return false;
	}

	/**
	 * Reads a string value.
	 *
	 * \param _jvValue The JSON value.
	 * \param _pjcContainer The JSON container.
	 * \param _wsValue Receives the value.
	 * \return Returns true if the value is a string.
	 **/
	bool CUiState::GetString( const lson::CJsonContainer::LSON_JSON_VALUE &_jvValue, lson::CJsonContainer * _pjcContainer,
		std::wstring &_wsValue ) {
		if ( _jvValue.vtType != lson::CJsonContainer::LSON_VT_STRING ) { return false; }
		std::string sTmp;
		CUtilities::ResolveAllEscapes( _pjcContainer->GetString( _jvValue.u.stString ), sTmp, true );
		_wsValue = ee::CExpEval::ToUtf16( sTmp );
		return true;
	}

	/**
	 * Adds a rectangle to a JSON object (as Left, Top, Right, and Bottom).
	 *
	 * \param _rRect The rectangle.
	 * \param _peParent The JSON object.
	 **/
	void CUiState::SaveRect( const lsw::LSW_RECT &_rRect, lson::CJson::LSON_ELEMENT * _peParent ) {
		MX_JSON_NUMBER( _DEC_S_DA554856_Left, _rRect.left, _peParent );
		MX_JSON_NUMBER( _DEC_S_2694592A_Top, _rRect.top, _peParent );
		MX_JSON_NUMBER( _DEC_S_750B5A10_Right, _rRect.right, _peParent );
		MX_JSON_NUMBER( _DEC_S_8EF37792_Bottom, _rRect.bottom, _peParent );
	}

	/**
	 * Reads a rectangle from a JSON object (Left, Top, Right, and Bottom).
	 *
	 * \param _pjvObject The JSON object.
	 * \param _pjcContainer The JSON container.
	 * \param _rRect Receives the rectangle.
	 * \return Returns true if the rectangle was read.
	 **/
	bool CUiState::LoadRect( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
		lsw::LSW_RECT &_rRect ) {
		double dLeft, dTop, dRight, dBottom;
		if ( !GetNumber( _pjvObject, _pjcContainer, _DEC_S_DA554856_Left, dLeft ) || !GetNumber( _pjvObject, _pjcContainer, _DEC_S_2694592A_Top, dTop ) ||
			!GetNumber( _pjvObject, _pjcContainer, _DEC_S_750B5A10_Right, dRight ) || !GetNumber( _pjvObject, _pjcContainer, _DEC_S_8EF37792_Bottom, dBottom ) ) { return false; }
		constexpr double dLimit = 1000000.0;
		if ( std::fabs( dLeft ) > dLimit || std::fabs( dTop ) > dLimit || std::fabs( dRight ) > dLimit || std::fabs( dBottom ) > dLimit ) { return false; }
		_rRect = lsw::LSW_RECT( static_cast<LONG>(dLeft), static_cast<LONG>(dTop), static_cast<LONG>(dRight), static_cast<LONG>(dBottom) );
		return true;
	}

	/**
	 * Determines whether enough of a window rectangle is on a monitor for the window to be put there.
	 *
	 * \param _rRect The window rectangle (screen coordinates).
	 * \return Returns true if the rectangle has a reasonable size and its title area is on a monitor.
	 **/
	bool CUiState::IsOnScreen( const lsw::LSW_RECT &_rRect ) {
		if ( _rRect.Width() < 50 || _rRect.Height() < 30 ) { return false; }
		// The top of the window (where it can be dragged) must be on a monitor.
		RECT rTitle = { _rRect.left + 16, _rRect.top, _rRect.right - 16, _rRect.top + 24 };
		return ::MonitorFromRect( &rTitle, MONITOR_DEFAULTTONULL ) != NULL;
	}

}	// namespace mx
