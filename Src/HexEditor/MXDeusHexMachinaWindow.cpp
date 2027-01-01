#include "MXDeusHexMachinaWindow.h"

#include "../Files/MXFile.h"
#include "../Layouts/MXBookmarkLayout.h"
#include "../Layouts/MXBookmarksLayout.h"
#include "../Layouts/MXExportHexLayout.h"
#include "../Layouts/MXExpressionEvaluatorLayout.h"
#include "../Layouts/MXFindResultsLayout.h"
#include "../Layouts/MXFindStringsLayout.h"
#include "../Layouts/MXFontDialogLayout.h"
#include "../Layouts/MXInspectorLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Layouts/MXMiniMapOptionsLayout.h"
#include "../Layouts/MXNumberInputLayout.h"
#include "../Layouts/MXOpenProcessLayout.h"
#include "../Layouts/MXPasteSpecialLayout.h"
#include "../Layouts/MXSelectRangeLayout.h"
#include "../MainWindow/MXMhsMainWindow.h"
#include "../MemHack/MXWindowMemHack.h"
#include "../NumberInputWindow/MXNumberInputDialog.h"
#include "../Utilities/MXUtilities.h"
#include "MXCopyFormatter.h"
#include "MXCopyPasteManager.h"
#include "MXFindProgressDialog.h"
#include "MXHexEditorCurProcess.h"
#include "MXHexEditorFile.h"
#include "MXHexEditorProcess.h"
#include "MXHexImport.h"

#include <Base/LSWWndClassEx.h>
#include <Rebar/LSWRebar.h>
#include <ToolBar/LSWToolBar.h>
#include <TreeListView/LSWTreeListView.h>


namespace mx {

	/** A setting of a kind of view that is saved: its name, the range of values it accepts, and how to read and write it. */
	struct MX_STYLE_FIELD {
		std::string																sName;																/**< The name of the setting. */
		double																	dMin;																/**< The lowest value accepted. */
		double																	dMax;																/**< The highest value accepted. */
		double																	(* pfGet)( const CHexEditorControl::MX_STYLE &_sStyle );			/**< Reads the setting. */
		void																	(* pfSet)( CHexEditorControl::MX_STYLE &_sStyle, double _dValue );	/**< Writes the setting. */
	};

#define MX_STYLE_FIELD_ENTRY( NAME, MEMBER, TYPE, MIN, MAX )																						\
	vRet.push_back( MX_STYLE_FIELD{ NAME, double( MIN ), double( MAX ),																				\
		[]( const CHexEditorControl::MX_STYLE &_sStyle ) -> double { return static_cast<double>(_sStyle.MEMBER); },								\
		[]( CHexEditorControl::MX_STYLE &_sStyle, double _dValue ) { _sStyle.MEMBER = static_cast<TYPE>(static_cast<int64_t>(_dValue)); } } )

	/**
	 * Gets the settings of a kind of view that are saved.
	 *
	 * \return Returns the settings that are saved.
	 **/
	static std::vector<MX_STYLE_FIELD> MX_StyleFields() {
		std::vector<MX_STYLE_FIELD> vRet;
		MX_STYLE_FIELD_ENTRY( _DEC_S_4854B169_CharSet, csCharSet, CCharSets::MX_CHAR_SETS, 0, CCharSets::MX_CS_VIETNAMESE );
		MX_STYLE_FIELD_ENTRY( _DEC_S_D7F5A7A0_AddressFormat, daAddressStyle.afFormat, CHexEditorControl::MX_ADDRESS_FMT, 0, CHexEditorControl::MX_AF_SHORT_DEC );
		MX_STYLE_FIELD_ENTRY( _DEC_S_FDD3D81B_AddressLowercaseHex, daAddressStyle.bLowercaseHex, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_E85C34D1_AddressColonIn, daAddressStyle.bShowColonIn, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_AA404485_AddressColonAfter, daAddressStyle.bShowColonAfter, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_715E0D36_AddressTypeSpec, daAddressStyle.bShowTypeSpec, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_A5119CBC_AddressMinimizeDigits, daAddressStyle.bMinimizeDigits, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_77707767_AddressShortSuffixW, daAddressStyle.bUseShortSuffixW, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_D86DB8D4_BytesPerRow, uiBytesPerRow, uint32_t, 1, 65536 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_13F4C624_DesiredBytesPerRow, uiDesiredBytesPerRow, uint32_t, 1, 65536 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_A12C489F_AutoWidth, bAutoWidth, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_04AEEA24_SwapLittleEndianGroups, bSwapLittleEndianGroups, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_EDCCC562_DivisionSpacing, ui64DivisionSpacing, uint64_t, 0, 0xFFFFFFFFULL );
		MX_STYLE_FIELD_ENTRY( _DEC_S_30BEBFBC_DivisionOffset, ui64DivisionOffset, uint64_t, 0, 0x1FFFFFFFFFFFFFULL );
		MX_STYLE_FIELD_ENTRY( _DEC_S_1B71C5CD_AutoHighlightSelection, bAutoHighlightSel, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_239AFF20_AutoHighlightCase, bAutoHighlightCase, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_ED8CC685_AutoHighlightWholeWord, bAutoHighlightWord, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_7A5E62F1_FloatDigits, ui32FloatDigits, uint32_t, 1, 100 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_813AC135_ShowAddressGutter, bShowAddressGutter, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_475274E0_ShowLeftNumbers, bShowLeftNumbers, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_21D5DDAD_ShowRightArea, bShowRightArea, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_530E9676_ShowMiniMap, bShowMiniMap, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_3C7FA2D5_ShowRuler, bShowRuler, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_E444EA73_ShowRulerLabels, bShowRulerLabels, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_8B220D2C_ShowRulerArrows, bShowRulerArrows, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_93C77EE4_SelectColumnMode, bSelectColumnMode, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_178FC0FD_LeftFormat, dfLeftNumbersFmt, MX_DATA_FMT, 0, MX_DF_PCM32 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_1BFAF874_GroupSize, uiGroupSize, uint32_t, 1, 65536 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_E597922D_SpacesBetweenBytes, uiSpacesBetweenBytes, uint32_t, 0, 64 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_49058E85_ExtraSpacesBetweenGroups, uiExtraSpacesBetweenGroups, uint32_t, 0, 64 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_2D588FA2_RightFormat, dfRightNumbersFmt, MX_DATA_FMT, 0, MX_DF_PCM32 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_AEEC6DBE_LeftAddrPadding, i32LeftAddrPadding, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_B9468434_PadAfterGutter, i32PadAfterGutterPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_E03AF141_PadBetweenNumbersAndText, i32PadBetweenNumbersAndTextPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_7F3A992B_PadNumbersLeft, i32PadNumbersLeftPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_5B1A3840_PadNumbersRight, i32PadNumbersRightPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_9B8CDF10_PadScrollableLeft, i32PadScrollableLeftPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_EAF56722_PadScrollableRight, i32PadScrollableRightPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_C70F6A3D_PadBeforeMiniMap, i32PadBeforeMiniMapPx, int32_t, 0, 1000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_6DFD5B11_LineSpacing, i32LineSpacingPx, int32_t, 0, 65535 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_6A4A50F2_RulerFormat, rfRulerFmt, CHexEditorControl::MX_RULER_FMT, 0, CHexEditorControl::MX_RF_DEC );
		MX_STYLE_FIELD_ENTRY( _DEC_S_1F961FC4_RulerDecimal, bDecimal, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_32F566AE_RulerNumbers, bNumbers, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_DEECDB6A_MiniMapWidth, i32MiniMapWidthPx, int32_t, 1, 10000 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_C45A801E_MiniMapColors, mmMiniMap.cColors, CMiniMap::MX_COLORS, 0, CMiniMap::MX_C_CUSTOM );
		MX_STYLE_FIELD_ENTRY( _DEC_S_2D3EA7F9_MiniMapBrightness, mmMiniMap.i32Brightness, int32_t, -100, 100 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_6E0085CC_MiniMapContrast, mmMiniMap.ui32Contrast, uint32_t, 0, 100 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_29570AC7_MiniMapZoom, mmMiniMap.ui32Zoom, uint32_t, 1, 64 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_A3678608_MiniMapBytesPerRow, mmMiniMap.ui32BytesPerRow, uint32_t, 1, 65536 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_18830C3E_MiniMapSnapLines, mmMiniMap.ui32SnapLines, uint32_t, 1, 65536 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_310AD05D_MiniMapCustomLow, mmMiniMap.crCusLow, COLORREF, 0, 0xFFFFFF );
		MX_STYLE_FIELD_ENTRY( _DEC_S_45ADD8CA_MiniMapCustomHigh, mmMiniMap.crCusHi, COLORREF, 0, 0xFFFFFF );
		MX_STYLE_FIELD_ENTRY( _DEC_S_36BDFDF3_MiniMapAutoSnap, mmMiniMap.bAutoSnap, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_6F2FDDBF_MiniMapRightSide, mmMiniMap.bRightSize, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_CA3FF88D_MiniMapHighlightStructs, mmMiniMap.bHighlightStructs, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_8A6E68A6_MiniMapLow, mmMiniMap.ui8Lo, uint8_t, 0, 255 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_6F7997E6_MiniMapHigh, mmMiniMap.ui8Hi, uint8_t, 0, 255 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_7C4639D9_HighlightNewLines, bHighlightNewLines, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_617D19F4_HighlightAlphaNumeric, bHighlightAlphaNumeric, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_7D2BBCF4_HighlightControl, bHighlightControl, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_62D463AB_HighlightNonAscii, bHighlightNonAscii, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_5778BE31_HighlightZeros, bHighlightZeros, bool, 0, 1 );
		MX_STYLE_FIELD_ENTRY( _DEC_S_987FBE34_HighlightPointers, bHighlightPointers, bool, 0, 1 );
		return vRet;
	}

#undef MX_STYLE_FIELD_ENTRY

	// == Members.
	// The main window class.
	ATOM CDeusHexMachinaWindow::m_aAtom = 0;

	CDeusHexMachinaWindow::CDeusHexMachinaWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout.ChangeClass( reinterpret_cast<LPCWSTR>(m_aAtom) ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pmhMemHack( reinterpret_cast<CWindowMemHack *>(_ui64Data) ) {
		static const struct {
			LPCWSTR				lpwsImageName;
			DWORD				dwConst;
		} sImages[] = {
			{ L"fn",			MX_I_NEW },
			{ L"fo",			MX_I_OPENFILE },
			{ L"cp",			MX_I_CURPROC },
			{ L"fs",			MX_I_SAVE },
			{ L"fsa",			MX_I_SAVEAS },
			{ L"sa",			MX_I_SAVEALL },
			{ L"fc",			MX_I_CLOSE },

			{ L"cut",			MX_I_CUT },
			{ L"copy",			MX_I_COPY },
			{ L"paste",			MX_I_PASTE },
			{ L"undo",			MX_I_UNDO },
			{ L"redo",			MX_I_REDO },
			
			{ L"find",			MX_I_FIND },
			{ L"goto",			MX_I_GOTO },
			
			{ L"calc",			MX_I_EXP },
			{ L"comp",			MX_I_COMPARE },
			{ L"his",			MX_I_HISTOGRAM },
		};
		m_iImages.Create( 24, 24, ILC_COLOR32, MX_I_TOTAL, MX_I_TOTAL );

		for ( size_t I = 0; I < MX_I_TOTAL; ++I ) {
			CSecureWString wsTemp = CSystem::GetResourcesPathW();
			wsTemp += sImages[I].lpwsImageName;
			wsTemp += L".bmp";

			m_bBitmaps[sImages[I].dwConst].LoadFromFile( wsTemp.c_str(), 0, 0, LR_CREATEDIBSECTION );
			m_iImageMap[sImages[I].dwConst] = m_iImages.Add( m_bBitmaps[sImages[I].dwConst].Handle() );
		}


		
		m_hecFgColors.DefaultDarkTheme_Fg();
		m_hecBgColors.DefaultDarkTheme_Bg();

		m_sOptions[CHexEditorControl::MX_EA_TEXT].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_HEX].ftFont = CHexEditorControl::MX_FT_FIXED_ROW;
		m_sOptions[CHexEditorControl::MX_EA_BINARY].ftFont = CHexEditorControl::MX_FT_FIXED_ROW;
		m_sOptions[CHexEditorControl::MX_EA_SCRIPT].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_TEMPLATE].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_EBCDIC].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_UTF16].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_UTF8].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_PROCESS].ftFont = CHexEditorControl::MX_FT_FIXED_ROW;
		m_sOptions[CHexEditorControl::MX_EA_CUR_PROCESS].ftFont = CHexEditorControl::MX_FT_FIXED_ROW;
		m_sOptions[CHexEditorControl::MX_EA_CODE].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;
		m_sOptions[CHexEditorControl::MX_EA_TAGGED].ftFont = CHexEditorControl::MX_FT_TEXT_VIEW;

		m_sOptions[CHexEditorControl::MX_EA_HEX].dfLeftNumbersFmt = MX_DF_HEX;
		m_sOptions[CHexEditorControl::MX_EA_HEX].dfRightNumbersFmt = MX_DF_CHAR;

		m_sOptions[CHexEditorControl::MX_EA_BINARY].dfLeftNumbersFmt = MX_DF_BIN;
		m_sOptions[CHexEditorControl::MX_EA_BINARY].dfRightNumbersFmt = MX_DF_CHAR;

		m_sOptions[CHexEditorControl::MX_EA_CUR_PROCESS].dfLeftNumbersFmt = MX_DF_HEX;
		m_sOptions[CHexEditorControl::MX_EA_CUR_PROCESS].dfRightNumbersFmt = MX_DF_CHAR;

		m_sOptions[CHexEditorControl::MX_EA_PROCESS].dfLeftNumbersFmt = MX_DF_HEX;
		m_sOptions[CHexEditorControl::MX_EA_PROCESS].dfRightNumbersFmt = MX_DF_CHAR;

		try {
			CInspector::DefaultSettings( m_isInspectorSettings );
		}
		catch ( ... ) {}
	}
	CDeusHexMachinaWindow::~CDeusHexMachinaWindow() {
		// The hex controls stop using their files first (the controls are deleted along with their windows below, and the files are
		//	deleted along with m_vTabs).  If the window was destroyed first (closed), Destroy() already did this and the controls are
		//	gone.
		ReleaseEditors();
		// Destroy the windows (hex controls, dockables, etc.) while everything they use (styles, fonts, colors, this object) is still
		//	alive.  CWidget's destructor would otherwise destroy them after the members of this class are gone.
		m_peeExpEval = nullptr;
		m_piInspector = nullptr;
		m_pfrwFindResults = nullptr;
		m_pbwBookmarks = nullptr;
		DestroyWindowNow();

		// Clipboards must not keep the files open after the window is gone.
		for ( auto I = m_vTabs.size(); I--; ) {
			CCopyPasteManager::ReleaseInterface( m_vTabs[I].pheiInterface.get() );
		}
	}

	// == Functions.
	// WM_INITDIALOG.
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::InitDialog() {
		CToolBar * plvToolBar = static_cast<CToolBar *>(FindChild( Layout::MX_W_TOOLBAR0 ));
		CRebar * plvRebar = static_cast<CRebar *>(FindChild( Layout::MX_W_REBAR0 ));

		ApplyHexSettings();
		CHexEditorControl::ChooseDefaultFont( m_fsFixedRowFont, m_wDpiY, Wnd() );
		CHexEditorControl::ChooseDefaultFont( m_fsTextViewFont, m_wDpiY, Wnd() );
		if ( m_pmhMemHack && m_pmhMemHack->UiState().hsHexSettings.bValid ) {
			ApplySavedFont( m_fsFixedRowFont, m_pmhMemHack->UiState().hsHexSettings.sfFixedRowFont );
			ApplySavedFont( m_fsTextViewFont, m_pmhMemHack->UiState().hsHexSettings.sfTextViewFont );
		}
		CHexEditorControl::ComputeFontMetrics( m_fsFixedRowFont, m_wDpiY, Wnd() );
		CHexEditorControl::ComputeFontMetrics( m_fsTextViewFont, m_wDpiY, Wnd() );

		plvToolBar->SetImageList( 0, m_iImages );
		//#define MX_TOOL_STR( TXT )					reinterpret_cast<INT_PTR>(TXT)
#define MX_TOOL_STR( TXT )						0
		const TBBUTTON bButtons[] = {
			// iBitmap							idCommand									fsState				fsStyle			bReserved	dwData	iString
			{ m_iImageMap[MX_I_NEW],			Layout::MX_M_FILE_NEW,						TBSTATE_ENABLED,	BTNS_AUTOSIZE | BTNS_DROPDOWN,	{ 0 },		0,		MX_TOOL_STR( L"New" ) },
			{ m_iImageMap[MX_I_OPENFILE],		Layout::MX_M_FILE_OPENFILE,					TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Open" ) },
			{ m_iImageMap[MX_I_CURPROC],		Layout::MX_M_FILE_OPENCURPROCESS,			TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Current Process" ) },
			{ m_iImageMap[MX_I_SAVE],			Layout::MX_M_FILE_SAVE,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Save" ) },
			{ m_iImageMap[MX_I_SAVEAS],			Layout::MX_M_FILE_SAVE_AS,					TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Save As" ) },
			{ m_iImageMap[MX_I_SAVEALL],		Layout::MX_M_FILE_SAVE_ALL,					TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Save All" ) },
			{ m_iImageMap[MX_I_CLOSE],			Layout::MX_M_FILE_CLOSE,					TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Close" ) },
			{ -1,								0,											TBSTATE_ENABLED,	BTNS_SEP,		{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_CUT],			Layout::MX_M_EDIT_CUT,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Cut" ) },
			{ m_iImageMap[MX_I_COPY],			Layout::MX_M_EDIT_COPY,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Copy" ) },
			{ m_iImageMap[MX_I_PASTE],			Layout::MX_M_EDIT_PASTE,					TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Paste" ) },
			{ m_iImageMap[MX_I_UNDO],			Layout::MX_M_EDIT_UNDO,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Undo" ) },
			{ m_iImageMap[MX_I_REDO],			Layout::MX_M_EDIT_REDO,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Redo" ) },
			{ -1,								0,											TBSTATE_ENABLED,	BTNS_SEP,		{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_FIND],			Layout::MX_M_FIND_FIND,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Find" ) },
			{ m_iImageMap[MX_I_GOTO],			Layout::MX_M_FIND_GOTO,						TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Goto" ) },
			{ -1,								0,											TBSTATE_ENABLED,	BTNS_SEP,		{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_EXP],			Layout::MX_M_TOOLS_EXPRESSION_EVALUATOR,	TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Expression Evaluator" ) },
			{ m_iImageMap[MX_I_COMPARE],		Layout::MX_M_TOOLS_COMPARE_FILES,			TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Compare Files" ) },
			{ m_iImageMap[MX_I_HISTOGRAM],		Layout::MX_M_TOOLS_HISTOGRAM,				TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		MX_TOOL_STR( L"Histogram/Entropy" ) },
		};
#undef MX_TOOL_STR

		plvToolBar->AddButtons( bButtons, std::size( bButtons ) );
		// The arrow beside New lists the kinds of files that can be created.
		plvToolBar->SetDropDownMenu( Layout::MX_M_FILE_NEW, Layout::FileNewDropDown(), 1, this );

		plvRebar->SetImageList( m_iImages );
		{
			LSW_REBARBANDINFO riRebarInfo;
			riRebarInfo.SetColors( ::GetSysColor( COLOR_BTNTEXT ), ::GetSysColor( COLOR_BTNFACE ) );
			riRebarInfo.SetStyle( RBBS_CHILDEDGE |
				RBBS_FIXEDBMP );
			riRebarInfo.SetChild( plvToolBar->Wnd() );
			riRebarInfo.SetChildSize( plvToolBar->GetMinBoundingRect().Width(), plvToolBar->GetMinBoundingRect().Height() );
			riRebarInfo.SetId( Layout::MX_W_TOOLBAR0 );
			plvRebar->InsertBand( -1, riRebarInfo );
		}

	   LSW_RECT rRebarRect = ClientRect( this );
	   ::MoveWindow( plvRebar->Wnd(), 0, 0, rRebarRect.Width(), plvRebar->WindowRect( this ).Height(), FALSE );

		plvRebar->UpdateRects();


		// ==== STATUS BAR ==== //
		CStatusBar * psbStatus = StatusBar();
		if ( psbStatus ) {
			const CStatusBar::LSW_STATUS_PART spParts[] = {
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 523, TRUE },			// MX_SB_MESSAGE
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 192-48-48, TRUE },		// MX_SB_POSITION_START
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 192-48, TRUE },			// MX_SB_VALUE_SEL
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 192, TRUE },			// MX_SB_FILE_SIZE
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 168, TRUE },			// MX_SB_VIEW_TYPE
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 132, TRUE },			// MX_SB_CHAR_SET

				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 96, TRUE },				// MX_SB_ENDIAN
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height() - 48, TRUE },				// MX_SB_CLIPBOARD
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height(), TRUE },					// MX_SB_INSERT_OVERWRITE
				{ rRebarRect.Width() - psbStatus->ClientRect( this ).Height(), TRUE },
			};
			psbStatus->SetParts( spParts, std::size( spParts ) );

			UpdateStatusBar_Clipboard();
		}
		UpdateStatusBar_InsertOverwrite();
		UpdateToolBar();


		m_pebEmulatorBar = new( std::nothrow ) CEmulatorBar( CPeControl::ChildLayout( Layout::MX_W_EMULATOR_BAR, WS_CLIPCHILDREN ), this );
		if ( m_pebEmulatorBar && m_pebEmulatorBar->Wnd() ) {
			::ShowWindow( m_pebEmulatorBar->Wnd(), SW_HIDE );
			m_pebEmulatorBar->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				EmulatorAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}

		// ==== SPLITTER ==== //
		CMultiSplitter * pwSplitter = MultiSplitter();
		CMultiSplitter::LSW_DT_ATTACH aAttach;
		aAttach.atAttachTo = CMultiSplitter::LSW_AT_RIGHT;
		aAttach.dwId = pwSplitter->RootId();
		aAttach.pwWidget = Tab();
		pwSplitter->Attach( aAttach );
		pwSplitter->ShowCursor( true );

		ForceSizeUpdate();

		if ( m_pmhMemHack && m_pmhMemHack->UiState().bHaveInspector ) {
			try {
				m_isInspectorSettings = m_pmhMemHack->UiState().sInspector;
				CInspector::FixSettings( m_isInspectorSettings );
			}
			catch ( ... ) {}
		}
		const CUiState::MX_WINDOW * pwSaved = m_pmhMemHack ? &m_pmhMemHack->UiState().wHexEditor : nullptr;
		if ( !pwSaved || pwSaved->IsOpen( CInspectorLayout::MX_II_MAINWINDOW, true ) ) { ShowInspector(); }
		if ( pwSaved && pwSaved->IsOpen( CExpressionEvaluatorLayout::MX_EE_MAINWINDOW, false ) ) { ShowExpEval(); }
		if ( pwSaved && pwSaved->IsOpen( CFindResultsLayout::MX_FRI_MAINWINDOW, false ) ) { ShowFindResults(); }
		if ( pwSaved && pwSaved->IsOpen( CBookmarksLayout::MX_BKW_MAINWINDOW, false ) ) { ShowBookmarks(); }
		if ( pwSaved && pwSaved->bValid ) {
			std::vector<CWidget *> vFixed;
			if ( Tab() ) { vFixed.push_back( Tab() ); }
			CUiState::RestoreLayout( MultiSplitter(), (*pwSaved), vFixed, KnownDockables() );
			CUiState::RestorePlacement( this, (*pwSaved) );
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_COMMAND dispatch.
	 * \brief Routes command notifications from menus, accelerators, or child controls.
	 *
	 * \param _wCtrlCode 0 = from menu, 1 = from accelerator; otherwise a control notification code.
	 * \param _wId The identifier for the command or control.
	 * \param _pwSrc The source control for control notifications; otherwise nullptr.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) {
		if ( _wId >= Layout::MX_M_SHOW_RECENT_BASE ) {
			// File -> Open Recent.
			_wId -= Layout::MX_M_SHOW_RECENT_BASE;
			if ( m_pmhMemHack && _wId < m_pmhMemHack->UiState().vRecentFiles.size() ) {
				try {
					const std::wstring wsPath = m_pmhMemHack->UiState().vRecentFiles[_wId].c_str();
					std::error_code ecError;
					if ( wsPath.size() && std::filesystem::is_regular_file( std::filesystem::path( wsPath ), ecError ) ) {
						Open( std::filesystem::path( wsPath ) );
					}
					else {
						m_pmhMemHack->UiState().RemoveRecentFile( wsPath );
						SetStatusBarText( (_DEC_WS_4F29F544_The_file_could_not_be_found__ + wsPath).c_str(), true );
					}
				}
				catch ( ... ) {}
			}
			return LSW_H_CONTINUE;
		}
		if ( _wId >= Layout::MX_M_USER_PROGRAMS_BASE && _wId < Layout::MX_M_SHOW_RECENT_BASE ) {
			if ( !m_pmhMemHack ) { return LSW_H_CONTINUE; }
			size_t stIdx = _wId - Layout::MX_M_USER_PROGRAMS_BASE;

			m_pmhMemHack->ExecuteProgramByIdx( stIdx );
			return LSW_H_CONTINUE;
		}


		auto phecControl = CurrentEditor();

		if ( _wCtrlCode == 1 ) {
			// Clipboard and Undo shortcuts typed into an edit box (the Inspector's value editor, the Expression Evaluator, etc.) are for
			//	the edit box, not for the data in the hex editor.
			HWND hFocus = ::GetFocus();
			if ( hFocus && (!phecControl || hFocus != phecControl->Wnd()) && ::IsChild( Wnd(), hFocus ) &&
				(::SendMessageW( hFocus, WM_GETDLGCODE, 0, 0 ) & DLGC_HASSETSEL) ) {
				switch ( _wId ) {
					case Layout::MX_M_EDIT_CUT : {
						::SendMessageW( hFocus, WM_CUT, 0, 0 );
						return LSW_H_HANDLED;
					}
					case Layout::MX_M_EDIT_COPY : {
						::SendMessageW( hFocus, WM_COPY, 0, 0 );
						return LSW_H_HANDLED;
					}
					case Layout::MX_M_EDIT_PASTE : {
						::SendMessageW( hFocus, WM_PASTE, 0, 0 );
						return LSW_H_HANDLED;
					}
					case Layout::MX_M_EDIT_UNDO : {
						::SendMessageW( hFocus, EM_UNDO, 0, 0 );
						return LSW_H_HANDLED;
					}
					case Layout::MX_M_EDIT_REDO : {
						return LSW_H_HANDLED;
					}
					case Layout::MX_M_SELECT_SELECT_ALL : {
						::SendMessageW( hFocus, EM_SETSEL, 0, -1 );
						return LSW_H_HANDLED;
					}
				}
			}
			// Ctrl+C in the Inspector copies its selected row.
			if ( _wId == Layout::MX_M_EDIT_COPY && m_piInspector && m_piInspector->HasFocus() ) {
				m_piInspector->CopyRow();
				return LSW_H_HANDLED;
			}
			if ( _wId == Layout::MX_M_EDIT_COPY && m_pfrwFindResults && m_pfrwFindResults->HasFocus() ) {
				m_pfrwFindResults->CopySelected();
				return LSW_H_HANDLED;
			}
		}

		// Anything done from the menu or an accelerator comes after the real-time edits typed so far, which become one Undo item.
		if ( phecControl ) { phecControl->FlushRealTimeUndo(); }

		switch ( _wId ) {
			case Layout::MX_M_FILE_OPENFILE : {
				Open();
				break;
			}
			case Layout::MX_M_FILE_OPENPROCESS : {
				OpenProcess();
				break;
			}
			case Layout::MX_M_FILE_OPENCURPROCESS : {
				OpenCurProcess();
				break;
			}
			case Layout::MX_M_FILE_NEW : {
				NewFile( m_nfLastNew );
				break;
			}
			case Layout::MX_M_FILE_NEW_TEXT_FILE : {
				NewFile( MX_NF_TEXT );
				break;
			}
			case Layout::MX_M_FILE_NEW_HEX_FILE : {
				NewFile( MX_NF_HEX );
				break;
			}
			case Layout::MX_M_FILE_NEW_UNICODE_FILE : {
				NewFile( MX_NF_UNICODE );
				break;
			}
			case Layout::MX_M_FILE_NEW_UTF8_FILE : {
				NewFile( MX_NF_UTF8 );
				break;
			}
			case Layout::MX_M_FILE_NEW_C_FILE : {
				NewFile( MX_NF_C );
				break;
			}
			case Layout::MX_M_FILE_NEW_HTML_FILE : {
				NewFile( MX_NF_HTML );
				break;
			}
			case Layout::MX_M_FILE_NEW_PHP_FILE : {
				NewFile( MX_NF_PHP );
				break;
			}
			case Layout::MX_M_FILE_NEW_XML_FILE : {
				NewFile( MX_NF_XML );
				break;
			}
			// Accelerators bypass the greyed-out menu items, so each of these checks again whether it can run.
			case Layout::MX_M_FILE_SAVE : {
				Save();
				break;
			}
			case Layout::MX_M_FILE_SAVE_AS : {
				SaveAs();
				break;
			}
			case Layout::MX_M_FILE_SAVE_A_COPY : {
				SaveACopy();
				break;
			}
			case Layout::MX_M_FILE_SAVE_SELECTION : {
				SaveSelection();
				break;
			}
			case Layout::MX_M_FILE_SAVE_ALL : {
				SaveAll();
				break;
			}
			case Layout::MX_M_FILE_REVERT_REFRESH : {
				RevertRefresh();
				break;
			}
			case Layout::MX_M_FILE_RENAME_FILE : {
				RenameFile();
				break;
			}
			case Layout::MX_M_FILE_DELETE_FILE : {
				DeleteCurrentFile();
				break;
			}
			case Layout::MX_M_FILE_CLOSE : {
				CloseTab();
				break;
			}
			case Layout::MX_M_FILE_CLOSE_ALL : {
				CloseAllTabs();
				break;
			}
			case Layout::MX_M_FILE_CLOSE_ALL_EXCEPT : {
				CloseOtherTabs();
				break;
			}
			case Layout::MX_M_FILE_COPY_FILE_PATH : {
				CopyFilePath();
				break;
			}
			case Layout::MX_M_FILE_COPY_FILE_NAME : {
				CopyFilePath( true );
				break;
			}
			case Layout::MX_M_FORMAT_UPPERCASE : {}								MX_FALLTHROUGH
			case Layout::MX_M_FORMAT_LOWERCASE : {}								MX_FALLTHROUGH
			case Layout::MX_M_FORMAT_CAPITALIZE : {}							MX_FALLTHROUGH
			case Layout::MX_M_FORMAT_DUPLICATE : {}								MX_FALLTHROUGH
			case Layout::MX_M_FORMAT_MOVE_LINES_UP : {}							MX_FALLTHROUGH
			case Layout::MX_M_FORMAT_MOVE_LINES_DOWN : {
				FormatCommand( _wId );
				break;
			}
			case Layout::MX_M_FILE_EXIT : {
				Close();
				// The window may be gone.
				return LSW_H_CONTINUE;
			}
			
			case Layout::MX_M_EDIT_UNDO : {
				Undo();
				break;
			}
			case Layout::MX_M_EDIT_REDO : {
				Redo();
				break;
			}

			case Layout::MX_M_EDIT_CUT : {
				Cut();
				break;
			}
			case Layout::MX_M_EDIT_COPY : {
				Copy();
				break;
			}
			case Layout::MX_M_EDIT_PASTE : {
				Paste();
				break;
			}
			case Layout::MX_M_EDIT_CLIPBOARD_0 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_1 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_2 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_3 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_4 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_5 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_6 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_7 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_8 : {}						MX_FALLTHROUGH
			case Layout::MX_M_EDIT_CLIPBOARD_9 : {
				SelectClipboard( size_t( _wId - Layout::MX_M_EDIT_CLIPBOARD_0 ) );
				break;
			}
			case Layout::MX_M_EDIT_CLEAR_CLIPBOARDS : {
				ClearClipboards();
				break;
			}
			case Layout::MX_M_EDIT_REAL_TIME_FILE_EDITING : {
				SetRealTimeFileEditing( !RealTimeFileEditing() );
				break;
			}
			case Layout::MX_M_EDIT_REAL_TIME_RAM_TEXT_EDITING : {
				SetRealTimeRamTextEditing( !RealTimeRamTextEditing() );
				break;
			}
			case Layout::MX_M_EDIT_INSERT_MODE : {
				// Process memory cannot grow, so it is always in Overwrite mode.
				if ( IsOverwriteMode() && !(phecControl && phecControl->IsProcess()) ) { ToggleOverwriteInsert(); }
				break;
			}
			case Layout::MX_M_EDIT_OVERWRITE_MODE : {
				if ( !IsOverwriteMode() ) { ToggleOverwriteInsert(); }
				break;
			}
			case Layout::MX_M_EDIT_CLEAR_ALL_CHANGES : {
				if ( phecControl ) { phecControl->ClearAllChanges(); }
				break;
			}
			case Layout::MX_M_EDIT_CLEAR_CHANGES : {
				if ( phecControl ) { phecControl->ClearSelectedChanges(); }
				break;
			}
			case Layout::MX_M_EDIT_CLEAR_CLICKED_CHANGE : {
				if ( phecControl ) { phecControl->ClearClickedChange(); }
				break;
			}
			case Layout::MX_M_EDIT_READ_ONLY : {
				ToggleReadOnly();
				break;
			}
			case Layout::MX_M_EDIT_KEEP_FILE_TIME : {
				ToggleKeepFileTime();
				break;
			}
			case Layout::MX_M_EDIT_PROPERTIES : {
				ShowProperties();
				break;
			}
			case Layout::MX_M_SELECT_SELECT_RANGE : {
				ShowSelectRange();
				break;
			}
			case Layout::MX_M_VIEW_FONT_CHANGE_FONT : {
				ShowChangeFont();
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_SET_STARTING_ADDRESS : {
				ShowSetStartingAddress();
				break;
			}
			case Layout::MX_M_FILE_EXPORT_HEX : {
				ExportHex();
				break;
			}
			case Layout::MX_M_FILE_IMPORT_HEX : {
				ImportHex();
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_HEX : {
				Copy( MX_CA_HEX_TEXT );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_DECIMAL : {
				Copy( MX_CA_DECIMAL_TEXT );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_BINARY : {
				Copy( MX_CA_BINARY_TEXT );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_C : {
				Copy( MX_CA_C_CODE );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_JAVA : {
				Copy( MX_CA_JAVA_CODE );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_PYTHON : {
				Copy( MX_CA_PYTHON_CODE );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_C_STRING : {
				Copy( MX_CA_C_STRING );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_CS_STRING : {
				Copy( MX_CA_CS_STRING );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_JAVA_STRING : {
				Copy( MX_CA_JAVA_STRING );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_JS_STRING : {
				Copy( MX_CA_JS_STRING );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_PYTHON_STRING : {
				Copy( MX_CA_PYTHON_STRING );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_8_BIT_HEX : {
				Copy( MX_CA_INTEL_8 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_16_BIT_HEX : {
				Copy( MX_CA_INTEL_16 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_32_BIT_HEX : {
				Copy( MX_CA_INTEL_32 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_MOTOROLA_S19 : {
				Copy( MX_CA_MOTOROLA_S19 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_MOTOROLA_S28 : {
				Copy( MX_CA_MOTOROLA_S28 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_MOTOROLA_S37 : {
				Copy( MX_CA_MOTOROLA_S37 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_HEX_EDITOR_AREAS : {
				Copy( MX_CA_HEX_EDITOR_AREAS );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_WEB_PAGE : {
				Copy( MX_CA_WEB_PAGE );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_RICH_TEXT : {
				Copy( MX_CA_RICH_TEXT );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_BASE64 : {
				Copy( MX_CA_BASE64 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_UUENCODING : {
				Copy( MX_CA_UUENCODING );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_UINT8 : {
				Copy( MX_CA_UINT8 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_INT8 : {
				Copy( MX_CA_INT8 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_UINT16 : {
				Copy( MX_CA_UINT16 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_INT16 : {
				Copy( MX_CA_INT16 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_UINT32 : {
				Copy( MX_CA_UINT32 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_INT32 : {
				Copy( MX_CA_INT32 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_UINT64 : {
				Copy( MX_CA_UINT64 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_INT64 : {
				Copy( MX_CA_INT64 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_P16 : {
				Copy( MX_CA_P16 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_P32 : {
				Copy( MX_CA_P32 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_P64 : {
				Copy( MX_CA_P64 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_FLOAT10 : {
				Copy( MX_CA_FLOAT10 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_FLOAT11 : {
				Copy( MX_CA_FLOAT11 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_BFLOAT : {
				Copy( MX_CA_BFLOAT );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_FLOAT16 : {
				Copy( MX_CA_FLOAT16 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_FLOAT32 : {
				Copy( MX_CA_FLOAT32 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_FLOAT64 : {
				Copy( MX_CA_FLOAT64 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_PCM8 : {
				Copy( MX_CA_PCM8 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_PCM16 : {
				Copy( MX_CA_PCM16 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_PCM24 : {
				Copy( MX_CA_PCM24 );
				break;
			}
			case Layout::MX_M_EDIT_COPY_AS_PCM32 : {
				Copy( MX_CA_PCM32 );
				break;
			}

			case Layout::MX_M_EDIT_DELETE : {
				DeleteSelectedOrCaret();
				break;
			}

			case Layout::MX_M_SELECT_SELECT_ALL : {
				SelectAll();
				break;
			}
			case Layout::MX_M_SELECT_WORD : {
				SelectWord();
				break;
			}
			case Layout::MX_M_SELECT_LINE : {
				SelectLine();
				break;
			}
			case Layout::MX_M_SELECT_REVSERSE_SELECTION : {
				ReverseSelection();
				break;
			}
			case Layout::MX_M_SELECT_MARK_SELECTION_START : {
				MarkSelectionStart();
				break;
			}
			case Layout::MX_M_SELECT_MARK_SELECTION_END : {
				MarkSelectionEnd();
				break;
			}
			case Layout::MX_M_SELECT_COLUMN_MODE : {
				ToggleColumnSelection();
				break;
			}
			case Layout::MX_M_SELECT_MOVE_SELECTION_BACK : {
				MoveSelectionBack();
				break;
			}
			case Layout::MX_M_SELECT_MOVE_SELECTION_FORWARD : {
				MoveSelectionForward();
				break;
			}
			
			case Layout::MX_M_FIND_GOTO : {
				ShowGoTo();
				break;
			}
			case Layout::MX_M_FIND_FIND : {
				ShowFind();
				break;
			}
			case Layout::MX_M_TOOLS_EXPRESSION_EVALUATOR : {
				ShowExpEval();
				break;
			}
			case Layout::MX_M_TOOLS_INSPECTOR : {
				ShowInspector();
				break;
			}
			case Layout::MX_M_FILE_CLEAR_RECENT : {
				if ( m_pmhMemHack ) { m_pmhMemHack->UiState().vRecentFiles.clear(); }
				break;
			}
			case Layout::MX_M_TOOLS_FIND_RESULTS : {
				ShowFindResults();
				break;
			}
			case Layout::MX_M_TOOLS_BOOKMARKS : {
				ShowBookmarks();
				break;
			}
			case Layout::MX_M_EDIT_PASTE_SPECIAL : {
				PasteSpecial();
				break;
			}
			case Layout::MX_M_EDIT_INSERT_FILE : {
				InsertOverwriteFile( true );
				break;
			}
			case Layout::MX_M_EDIT_OVERWRITE_FILE : {
				InsertOverwriteFile( false );
				break;
			}
			case Layout::MX_M_EDIT_INSERT_BYTES : {
				EditBytes( CEditBytesLayout::MX_EBM_INSERT );
				break;
			}
			case Layout::MX_M_EDIT_OVERWRITE_BYTES : {
				EditBytes( CEditBytesLayout::MX_EBM_OVERWRITE );
				break;
			}
			case Layout::MX_M_EDIT_SET_FILE_SIZE : {
				EditBytes( CEditBytesLayout::MX_EBM_SET_SIZE );
				break;
			}
			case Layout::MX_M_EDIT_INSERT_COLOR : {
				InsertColor();
				break;
			}
			case Layout::MX_M_EDIT_INSERT_DATE : {
				InsertDateTime();
				break;
			}
			case Layout::MX_M_TOOLS_WINDOWS_CALCULATOR : {
				::ShellExecuteW( Wnd(), nullptr, _DEC_WS_9A9A2865_Calc_exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
				break;
			}
			case Layout::MX_M_TOOLS_WINDOWS_NOTEPAD : {
				::ShellExecuteW( Wnd(), nullptr, _DEC_WS_6DAC8A48_Notepad_exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
				break;
			}
			case Layout::MX_M_FIND_FIND_NEXT : {
				FindAgain( false );
				break;
			}
			case Layout::MX_M_FIND_FIND_PREV : {
				FindAgain( true );
				break;
			}
			case Layout::MX_M_FIND_REPLACE : {
				ShowFind( true );
				break;
			}
			case Layout::MX_M_FIND_REPLACE_NEXT : {
				ReplaceAgain( false );
				break;
			}
			case Layout::MX_M_FIND_REPLACE_PREV : {
				ReplaceAgain( true );
				break;
			}
			case Layout::MX_M_FIND_FIND_STRINGS : {
				ShowFindStrings();
				break;
			}
			case Layout::MX_M_FIND_GOTO_AGAIN : {
				GoToAgain();
				break;
			}
			case Layout::MX_M_FIND_PREV_SECTOR : {
				GoToSector( true );
				break;
			}
			case Layout::MX_M_FIND_NEXT_SECTOR : {
				GoToSector( false );
				break;
			}
			case Layout::MX_M_FIND_ADD_BOOKMARK : {
				ShowAddBookmark();
				break;
			}
			case Layout::MX_M_FIND_TOGGLE_BOOKMARK : {
				ToggleBookmark();
				break;
			}
			case Layout::MX_M_FIND_NEXT_BOOKMARK : {
				GoToBookmark( false );
				break;
			}
			case Layout::MX_M_FIND_PREV_BOOKMARK : {
				GoToBookmark( true );
				break;
			}
			case Layout::MX_M_FIND_CLEAR_BOOKMARKS : {
				ClearBookmarks();
				break;
			}


			case Layout::MX_M_VIEW_EDIT_AS_TEXT : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_TEXT );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_HEX : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_HEX );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_BINARY : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_BINARY );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_SCRIPT : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_SCRIPT );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_TEMPLATE : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_TEMPLATE );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_EBCDIC : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_EBCDIC );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_UNICODE : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_UTF16 );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_UTF8 : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_UTF8 );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_PROCESS : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_PROCESS );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_CODE : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_CODE );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_TAGGED : {
				if ( phecControl ) {
					phecControl->SetViewType( CHexEditorControl::MX_EA_TAGGED );
					UpdateStatusBar_ViewType();
				}
				break;
			}
			case Layout::MX_M_VIEW_EDIT_AS_TOGGLE : {
				if ( phecControl ) {
					if ( phecControl->GetViewType() != CHexEditorControl::MX_EA_HEX ) {
						phecControl->SetViewType( CHexEditorControl::MX_EA_HEX );
					}
					else {
						phecControl->SetViewType( CHexEditorControl::MX_EA_TEXT );
					}
				}
				break;
			}

			case Layout::MX_M_VIEW_FONT_LINE_SPACING : {
				ShowSetLineSpacing();
				break;
			}
			case Layout::MX_M_VIEW_FONT_ENLARGE_FONT : {
				EnlargeFont();
				break;
			}
			case Layout::MX_M_VIEW_FONT_SHRINK_FONT : {
				EnsmallFont();
				break;
			}
			case Layout::MX_M_VIEW_FONT_RESET_FONT_SIZE : {
				ResetFontSize();
				break;
			}
			case Layout::MX_M_VIEW_FONT_RESET_FONT : {
				ResetFont();
				break;
			}
			case Layout::MX_M_VIEW_FONT_USE_DEFAULT_FONT : {
				if ( phecControl && !phecControl->SetUseDefaultFont( !phecControl->GetUseDefaultFont() ) ) {
					SetStatusBarText( _DEC_WS_1468A1DF_Internal_error_.c_str(), true );
				}
				break;
			}

			case Layout::MX_M_VIEW_CHAR_SET_ASCII : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_ASCII );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_ASCII_ANSI : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_ASCII_ANSI );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_ASCII_OEM : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_ASCII_OEM );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_EBCDIC : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_EBCDIC );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_UNICODE : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_UNICODE );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_UTF8 : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_UTF8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_MACINTOSH : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_MACINTOSH );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_ARABIC_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_ARABIC_WINDOWS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_ARABIC_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_ARABIC_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_BALTIC_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_BALTIC_WINDOWS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_BALTIC_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_BALTIC_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_CHINESE_SIMP : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_CHINESE_SIMPLIFIED );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_CHINESE_TRAD : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_CHINESE_TRADITIONAL );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_CYRILLIC_WINDOWS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_KOI8R : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_CYRILLIC_KOI8_R );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_KOI8U : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_CYRILLIC_KOI8_U );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_CYRILLIC_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_EASTERN_EUR_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_EASTERN_EUROPE_WINDOWS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_EASTERN_EUR_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_EASTERN_EUROPE_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_GREEK_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_GREEK_WINDOWS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_GREEK_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_GREEK_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_HEBREW_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_HEBREW_WINDOWS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_HEBREW_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_HEBREW_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_JAPANESE_JIS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_JAPANESE_JIS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_JAPANESE_EUC : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_JAPANESE_EUC_JP );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_KOREAN : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_KOREAN );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_THAI : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_THAI );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_TURKISH_WINDOWS : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_TURKISH_WINDWOS );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_TURKISH_ISO : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_TURKISH_ISO );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_CHAR_SET_VIETNAMESE : {
				if ( phecControl ) {
					phecControl->SetCharacterSet( CCharSets::MX_CS_VIETNAMESE );
					RecalcAllBut( phecControl );
				}
				break;
			}

			case Layout::MX_M_VIEW_ADDRESSES_SHOW_LINE_NUMBERS_ADDRESSES : {
				if ( phecControl ) {
					phecControl->SetShowAddressGutter( !phecControl->GetShowAddressGutter() );
				}
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_HEX : {
				if ( phecControl ) {
					phecControl->SetAddressGutterFmt( CHexEditorControl::MX_AF_BYTES_HEX );
				}
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_DEC : {
				if ( phecControl ) {
					phecControl->SetAddressGutterFmt( CHexEditorControl::MX_AF_BYTES_DEC );
				}
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_OCT : {
				if ( phecControl ) {
					phecControl->SetAddressGutterFmt( CHexEditorControl::MX_AF_BYTES_OCT );
				}
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_LINE_DEC : {
				if ( phecControl ) {
					phecControl->SetAddressGutterFmt( CHexEditorControl::MX_AF_LINE_NUMBER );
				}
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_SHORT_HEX : {
				if ( phecControl ) {
					phecControl->SetAddressGutterFmt( CHexEditorControl::MX_AF_SHORT_HEX );
				}
				break;
			}
			case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_SHORT_DEC : {
				if ( phecControl ) {
					phecControl->SetAddressGutterFmt( CHexEditorControl::MX_AF_SHORT_DEC );
				}
				break;
			}

			case Layout::MX_M_VIEW_LINE_WIDTH_4_BYTES : {
				if ( phecControl ) {
					phecControl->SetLineWidth( 4 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_8_BYTES : {
				if ( phecControl ) {
					phecControl->SetLineWidth( 8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_12_BYTES : {
				if ( phecControl ) {
					phecControl->SetLineWidth( 12 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_16_BYTES : {
				if ( phecControl ) {
					phecControl->SetLineWidth( 16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_20_BYTES : {
				if ( phecControl ) {
					phecControl->SetLineWidth( 20 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_40_BYTES : {
				if ( phecControl ) {
					phecControl->SetLineWidth( 40 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_AUTO : {
				if ( phecControl ) {
					phecControl->SetLineWidthdAuto( true );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_CUSTOM : {
				ShowSetCustomLineWidth();
				break;
			}
			case Layout::MX_M_VIEW_LINE_WIDTH_DEFAULT : {
				if ( phecControl ) {
					phecControl->SetUseDefaultLineWidth( !phecControl->GetUseDefaultLineWidth() );
					RecalcAllBut( phecControl );
				}
				break;
			}

			case Layout::MX_M_VIEW_GROUP_BY_BYTE : {
				if ( phecControl ) {
					phecControl->SetGroupSize( 1 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_GROUP_BY_SHORT : {
				if ( phecControl ) {
					phecControl->SetGroupSize( 2 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_GROUP_BY_INT : {
				if ( phecControl ) {
					phecControl->SetGroupSize( 4 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_GROUP_BY_INT64 : {
				if ( phecControl ) {
					phecControl->SetGroupSize( 8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_GROUP_BY_CUSTOM : {
				ShowSetGroupWidth();
				break;
			}
			case Layout::MX_M_VIEW_GROUP_BY_SWAP : {
				if ( phecControl && phecControl->GetGroupSize() > 1 ) {
					phecControl->SetSwapGroups( !phecControl->GetSwapGroups() );
					RecalcAllBut( phecControl );
				}
				break;
			}

			case Layout::MX_M_VIEW_DIVISION_LINES_NONE : {
				if ( phecControl ) {
					phecControl->SetDivionLines( 0 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_DIVISION_LINES_1_BYTE : {
				if ( phecControl ) {
					phecControl->SetDivionLines( 1 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_DIVISION_LINES_2_BYTES : {
				if ( phecControl ) {
					phecControl->SetDivionLines( 2 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_DIVISION_LINES_4_BYTES : {
				if ( phecControl ) {
					phecControl->SetDivionLines( 4 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_DIVISION_LINES_8_BYTES : {
				if ( phecControl ) {
					phecControl->SetDivionLines( 8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_DIVISION_LINES_CUSTOM : {
				ShowSetDivisionLines();
				break;
			}
			case Layout::MX_M_VIEW_DIVISION_LINES_SET_STARTING : {
				ShowSetDivisionOffset();
				break;
			}

			case Layout::MX_M_VIEW_LEFT_AREA_HEX : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_HEX );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_CHAR : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_CHAR );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_OCTAL : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_OCT );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_BINARY : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_BIN );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_DECIMAL : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_DEC );
					RecalcAllBut( phecControl );
				}
				break;
			}

			case Layout::MX_M_VIEW_LEFT_AREA_UINT8 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_UINT8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_INT8 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_INT8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_UINT16 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_UINT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_INT16 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_INT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_UINT32 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_UINT32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_INT32 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_INT32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_UINT64 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_UINT64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_INT64 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_INT64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_POINTER16 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_POINTER16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_POINTER32 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_POINTER32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_POINTER64 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_POINTER64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_FLOAT10 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_FLOAT10 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_FLOAT11 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_FLOAT11 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_BFLOAT16 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_BFLOAT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_FLOAT16 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_FLOAT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_FLOAT32 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_FLOAT32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_FLOAT64 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_FLOAT64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_PCM8 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_PCM8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_PCM16 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_PCM16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_PCM24 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_PCM24 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_LEFT_AREA_PCM32 : {
				if ( phecControl ) {
					phecControl->SetLeftAreaFormat( MX_DF_PCM32 );
					RecalcAllBut( phecControl );
				}
				break;
			}


			case Layout::MX_M_VIEW_RIGHT_AREA_HEX : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_HEX );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_CHAR : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_CHAR );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_OCTAL : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_OCT );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_BINARY : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_BIN );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_DECIMAL : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_DEC );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_UINT8 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_UINT8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_INT8 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_INT8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_UINT16 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_UINT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_INT16 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_INT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_UINT32 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_UINT32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_INT32 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_INT32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_UINT64 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_UINT64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_INT64 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_INT64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_POINTER16 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_POINTER16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_POINTER32 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_POINTER32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_POINTER64 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_POINTER64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT10 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_FLOAT10 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT11 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_FLOAT11 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_BFLOAT16 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_BFLOAT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT16 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_FLOAT16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT32 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_FLOAT32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT64 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_FLOAT64 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_PCM8 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_PCM8 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_PCM16 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_PCM16 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_PCM24 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_PCM24 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_PCM32 : {
				if ( phecControl ) {
					phecControl->SetRightAreaFormat( MX_DF_PCM32 );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_RIGHT_AREA_HIDE : {
				if ( phecControl ) {
					phecControl->HideRightArea();
					RecalcAllBut( phecControl );
				}
				break;
			}

			case Layout::MX_M_VIEW_HIGHLIGHTING_LINEFEED_CHARS : {
				if ( phecControl ) {
					phecControl->SetHighlightingLinefeed( !phecControl->GetHighlightingLinefeed() );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_ALPHA_CHARS : {
				if ( phecControl ) {
					phecControl->SetHighlightingAlphaNumeric( !phecControl->GetHighlightingAlphaNumeric() );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_CONTROL_CHARS : {
				if ( phecControl ) {
					phecControl->SetHighlightingControl( !phecControl->GetHighlightingControl() );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_NON_ASCII : {
				if ( phecControl ) {
					phecControl->SetHighlightingNonAscii( !phecControl->GetHighlightingNonAscii() );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_ZEROES : {
				if ( phecControl ) {
					phecControl->SetHighlightingZeros( !phecControl->GetHighlightingZeros() );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_POINTERS : {
				if ( phecControl ) {
					phecControl->SetHighlightingPointers( !phecControl->GetHighlightingPointers() );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_SEL : {
				if ( phecControl ) {
					phecControl->SetAutoHighlightSel( !phecControl->GetAutoHighlightSel() );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS_CASE : {
				if ( phecControl ) {
					phecControl->SetAutoHighlightCase( !phecControl->GetAutoHighlightCase() );
					RecalcAllBut( phecControl );
				}
				break;
			}
			case Layout::MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS_WORD : {
				if ( phecControl ) {
					phecControl->SetAutoHighlightWord( !phecControl->GetAutoHighlightWord() );
					RecalcAllBut( phecControl );
				}
				break;
			}

			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_HEX : {}				MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_DEC : {}				MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_DEC_HEX : {}			MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_OCT : {}				MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_LINE_DEC : {}				MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_SHORT_HEX : {}			MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_SHORT_DEC : {
				SetStatusFormat( &MX_OPTIONS::MX_HEX_EDITOR::ui32StatusPosFmt, uint32_t( _wId - Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_HEX ) );
				break;
			}
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_HEX : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_DEC : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_DEC_HEX : {}	MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_OCT : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_LINE_DEC : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_SHORT_HEX : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_SHORT_DEC : {
				SetStatusFormat( &MX_OPTIONS::MX_HEX_EDITOR::ui32StatusSizeFmt, uint32_t( _wId - Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_HEX ) );
				break;
			}
			case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_COMMAS : {
				if ( m_pmhMemHack ) {
					MX_OPTIONS oOptions = m_pmhMemHack->Options();
					oOptions.heHexEditorOptions.bStatusSizeCommas = !oOptions.heHexEditorOptions.bStatusSizeCommas;
					m_pmhMemHack->SetOptions( oOptions );
					UpdateStatusBar_Size();
				}
				break;
			}
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_HEX : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_DEC : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_DEC_HEX : {}	MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_OCT : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_LINE_DEC : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_SHORT_HEX : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_SHORT_DEC : {
				SetStatusFormat( &MX_OPTIONS::MX_HEX_EDITOR::ui32StatusSelFmt, uint32_t( _wId - Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_HEX ) );
				break;
			}
			case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC : {}				MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_HEX : {}				MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC_HEX : {}			MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC_HEX_BIN : {}		MX_FALLTHROUGH
			case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_NONE : {
				SetStatusFormat( &MX_OPTIONS::MX_HEX_EDITOR::ui32StatusValueFmt, uint32_t( _wId - Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC ) );
				break;
			}

			case Layout::MX_M_VIEW_ENDIAN_LE : {
				SetEndian( false );
				break;
			}
			case Layout::MX_M_VIEW_ENDIAN_BE : {
				SetEndian( true );
				break;
			}
			case Layout::MX_M_VIEW_ENDIAN_TOGGLE : {
				if ( phecControl ) { SetEndian( !phecControl->IsBigEndian() ); }
				break;
			}

			case Layout::MX_M_VIEW_RULER_SHOW : {
				if ( phecControl ) {
					phecControl->SetShowRuler( !phecControl->GetShowRuler() );
				}
				break;
			}
			case Layout::MX_M_VIEW_RULER_SHOW_LABELS : {
				if ( phecControl ) {
					phecControl->SetShowRulerLabels( !phecControl->GetShowRulerLabels() );
				}
				break;
			}
			case Layout::MX_M_VIEW_RULER_SHOW_ARROWS : {
				if ( phecControl ) {
					phecControl->SetShowRulerCaret( !phecControl->GetShowRulerCaret() );
				}
				break;
			}
			case Layout::MX_M_VIEW_RULER_DISPLAY_FMT_HEX : {
				if ( phecControl ) {
					phecControl->SetRulerFormat( CHexEditorControl::MX_RF_HEX );
				}
				break;
			}
			case Layout::MX_M_VIEW_RULER_DISPLAY_FMT_DEC : {
				if ( phecControl ) {
					phecControl->SetRulerFormat( CHexEditorControl::MX_RF_DEC );
				}
				break;
			}
			case Layout::MX_M_VIEW_MINI_MAP_SHOW : {
				if ( phecControl ) {
					phecControl->SetShowMiniMap( !phecControl->GetShowMiniMap() );
				}
				break;
			}
			case Layout::MX_M_VIEW_MINI_MAP_OPTIONS : {
				ShowMiniMapOptions();
				break;
			}
			case Layout::MX_M_VIEW_EMULATED_MEMORY : {
				const size_t sIdx = CurrentTab();
				if ( sIdx != SIZE_MAX && !ToggleEmulatedMemory( sIdx ) && !TabIsEmulated( sIdx ) && TabProcessId( sIdx ) == 0 ) {
					SetStatusBarText( _DEC_WS_567B4BA4_Open_a_process_to_view_its_emulated_memory_.c_str(), true, 0 );
				}
				break;
			}
			case Layout::MX_M_VIEW_EMULATOR_REFRESH : {
				const size_t sIdx = CurrentTab();
				CEmulatedProcess * pepProcess = TabProcess( sIdx );
				if ( pepProcess && pepProcess->IsEmulated() ) {
					pepProcess->RefreshEmulator( true );
					ProcessEmulationChanged( pepProcess, true );
				}
				break;
			}
		}
		// Any command can change what the toolbar buttons can do (Undo/Redo, clipboards, tabs, etc.)
		UpdateToolBar();
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles TBN_GETINFOTIPW: supplies the tooltips of the toolbar buttons.  The text is decrypted only when it is needed.
	 *
	 * \param _pgitTip The notification data.  iItem is the command ID of the button.
	 * \return Returns LSW_H_HANDLED if text was supplied.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::TbnGetInfoTip( LPNMTBGETINFOTIPW _pgitTip ) {
		if ( !_pgitTip || !_pgitTip->pszText || _pgitTip->cchTextMax <= 0 ) { return LSW_H_CONTINUE; }
		try {
			CSecureWString swsTip;
			switch ( _pgitTip->iItem ) {
				case Layout::MX_M_FILE_NEW : { swsTip = _DEC_WS_53AE02A5_New; break; }
				case Layout::MX_M_FILE_OPENFILE : { swsTip = _DEC_WS_6C2A2DB6_Open_File; break; }
				case Layout::MX_M_FILE_OPENCURPROCESS : { swsTip = _DEC_WS_D1788D14_Open_Current_Process; break; }
				case Layout::MX_M_FILE_SAVE : { swsTip = _DEC_WS_F55495E0_Save; break; }
				case Layout::MX_M_FILE_SAVE_AS : { swsTip = _DEC_WS_2EB0FAD7_Save_As; break; }
				case Layout::MX_M_FILE_SAVE_ALL : { swsTip = _DEC_WS_43C53BED_Save_All; break; }
				case Layout::MX_M_FILE_CLOSE : { swsTip = _DEC_WS_D2C0AEC0_Close; break; }
				case Layout::MX_M_EDIT_CUT : { swsTip = _DEC_WS_88BDD21D_Cut; break; }
				case Layout::MX_M_EDIT_COPY : { swsTip = _DEC_WS_ED8814BC_Copy; break; }
				case Layout::MX_M_EDIT_PASTE : { swsTip = _DEC_WS_5D97579C_Paste; break; }
				case Layout::MX_M_EDIT_UNDO : { swsTip = _DEC_WS_434214CC_Undo; break; }
				case Layout::MX_M_EDIT_REDO : { swsTip = _DEC_WS_D2C0C394_Redo; break; }
				case Layout::MX_M_FIND_FIND : { swsTip = _DEC_WS_699CCB3A_Find; break; }
				case Layout::MX_M_FIND_GOTO : { swsTip = _DEC_WS_74233668_Go_To; break; }
				case Layout::MX_M_TOOLS_EXPRESSION_EVALUATOR : { swsTip = _DEC_WS_54B37832_Expression_Evaluator; break; }
				case Layout::MX_M_TOOLS_COMPARE_FILES : { swsTip = _DEC_WS_4265EB07_Compare_Files; break; }
				case Layout::MX_M_TOOLS_HISTOGRAM : { swsTip = _DEC_WS_BEFDEA03_Histogram_Entropy; break; }
				default : { return LSW_H_CONTINUE; }
			}
			::wcsncpy_s( _pgitTip->pszText, static_cast<size_t>(_pgitTip->cchTextMax), swsTip.c_str(), _TRUNCATE );
			return LSW_H_HANDLED;
		}
		catch ( ... ) { return LSW_H_CONTINUE; }
	}

	/**
	 * Custom user-defined message handler.
	 * \brief Handles WM_USER and other private messages.
	 *
	 * \param _uMsg Message identifier.
	 * \param _wParam WPARAM data.
	 * \param _lParam LPARAM data.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::CustomPrivateMsg( UINT _uMsg, WPARAM _wParam, LPARAM /*_lParam*/ ) {
		switch ( _uMsg ) {
			case CMhsMainWindow::MX_CM_UPDATE_HEX_SIBLINGS : {
				RecalcAllBut( reinterpret_cast<CHexEditorControl *>(_wParam) );
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

	// WM_COMMAND from menu.
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::MenuCommand( WORD _wId ) {
		return Command( 0, _wId, NULL );
	}

	/**
	 * Handles WM_CONTEXTMENU.  Right-clicking the hex editor shows its context menu.
	 *
	 * \param _pwControl The control that was right-clicked.
	 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) {
		if ( ShowHexContextMenu( _pwControl, _iX, _iY ) ) { return LSW_H_HANDLED; }
		return lsw::CMainWindow::ContextMenu( _pwControl, _iX, _iY );
	}

	/**
	 * Shows the hex editor's context menu.  Called by the hex control itself when it gets WM_CONTEXTMENU.
	 *
	 * \param _pwControl The hex control.
	 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \return Returns true if a menu was shown.
	 **/
	bool CDeusHexMachinaWindow::ShowHexContextMenu( lsw::CWidget * _pwControl, INT _iX, INT _iY ) {
		auto phecControl = CurrentEditor();
		if ( phecControl && _pwControl == phecControl ) {
			// Right-clicking the Mini Map shows its options.
			if ( !(_iX == -1 && _iY == -1) ) {
				POINT ptClient = { _iX, _iY };
				if ( ::ScreenToClient( phecControl->Wnd(), &ptClient ) && phecControl->PointIsOverMiniMap( ptClient ) ) {
					ShowMiniMapOptions();
					return true;
				}
			}
			// A menu opened with the keyboard applies to the caret rather than to the last address right-clicked.
			if ( _iX == -1 && _iY == -1 ) { phecControl->ForgetContextAddress(); }

			// The items are enabled and checked by InitMenuPopup(), and their commands go to Command(), as for the Edit menu.  The
			//	shortcuts are only shown (they belong to the main menu).
			LSW_MENU_ITEM miMenuBar[] = {
				//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen																bSkip	aHotkey
				{ FALSE,		Layout::MX_M_EDIT_CUT,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6E69B475_Cu_t, _LEN_6E69B475 ),									FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'X', Layout::MX_M_EDIT_CUT } },
				{ FALSE,		Layout::MX_M_EDIT_COPY,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_446FE619__Copy, _LEN_446FE619 ),								FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'C', Layout::MX_M_EDIT_COPY } },
				{ FALSE,		Layout::MX_M_EDIT_PASTE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FB82E709__Paste, _LEN_FB82E709 ),								FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'V', Layout::MX_M_EDIT_PASTE } },
				{ FALSE,		Layout::MX_M_EDIT_DELETE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3DBE79B1_Delete, _LEN_3DBE79B1 ),								FALSE },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_SELECT_SELECT_ALL,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0D2831F4_Select__All, _LEN_0D2831F4 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'A', Layout::MX_M_SELECT_SELECT_ALL } },
				{ FALSE,		MX_M_CONTEXT_SELECT_ITEM,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CC9D9D8D__Select, _LEN_CC9D9D8D ),								FALSE },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_EDIT_CLEAR_CLICKED_CHANGE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F9891940_Clear_Change_Highlight_at_Clic_ked_Address, _LEN_F9891940 ),	FALSE },
				{ FALSE,		Layout::MX_M_EDIT_CLEAR_CHANGES,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_84FED5C2_Clear__Selected_Change_Highlights, _LEN_84FED5C2 ),	FALSE },
				{ FALSE,		Layout::MX_M_EDIT_CLEAR_ALL_CHANGES,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A91F09F9_Clear_All_C_hange_Highlights, _LEN_A91F09F9 ),			FALSE },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_EDIT_READ_ONLY,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_03A5AEDB_Read__Only, _LEN_03A5AEDB ),							FALSE },
				{ FALSE,		Layout::MX_M_EDIT_KEEP_FILE_TIME,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_381FB8E7__Keep_File_Time, _LEN_381FB8E7 ),						FALSE },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_EDIT_PROPERTIES,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CB94BF68_Prop_erties, _LEN_CB94BF68 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_RETURN, Layout::MX_M_EDIT_PROPERTIES } },
			};
			LSW_MENU_ITEM miSelect[] = {
				//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen																bSkip	aHotkey
				{ FALSE,		Layout::MX_M_SELECT_SELECT_RANGE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2ED4F2F2__Select_Range___, _LEN_2ED4F2F2 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), 'A', Layout::MX_M_SELECT_SELECT_RANGE } },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_SELECT_MARK_SELECTION_START,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3AD86671__Mark_Selection_Start, _LEN_3AD86671 ),				FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), VK_OEM_COMMA, Layout::MX_M_SELECT_MARK_SELECTION_START } },
				{ FALSE,		Layout::MX_M_SELECT_MARK_SELECTION_END,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_235B2698_Mark_Selection__End, _LEN_235B2698 ),					FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), VK_OEM_PERIOD, Layout::MX_M_SELECT_MARK_SELECTION_END } },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_SELECT_EXPAND_SELECTION,			FALSE,		FALSE,		FALSE,		MW_MENU_TXT( _T_48180F4F_E_xpand_Selection, _LEN_48180F4F ),					FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'J', Layout::MX_M_SELECT_EXPAND_SELECTION } },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_SELECT_REVSERSE_SELECTION,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D0352186__Reverse_Selection, _LEN_D0352186 ),					FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_OEM_7, Layout::MX_M_SELECT_REVSERSE_SELECTION } },
				{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
				{ FALSE,		Layout::MX_M_FILE_SAVE_SELECTION,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B78BF6D5_Save_Selec_tion___, _LEN_B78BF6D5 ),					FALSE },
			};

			const LSW_MENU_LAYOUT miMenus[] = {
				{
					MX_M_CONTEXT_MENU,
					0,
					0,
					std::size( miMenuBar ),
					miMenuBar
				},
				{
					MX_M_CONTEXT_SELECT,
					MX_M_CONTEXT_MENU,
					MX_M_CONTEXT_SELECT_ITEM,
					std::size( miSelect ),
					miSelect
				},
			};
			mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
			return plmLayout->CreatePopupMenuEx( this, miMenus, std::size( miMenus ), _iX, _iY );
		}
		return false;
	}

	/**
	 * Shows the menu of a tab when its header is right-clicked.  The right-clicked tab becomes the current tab.
	 *
	 * \param _iTab The index of the tab.
	 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \return Returns true if a menu was shown.
	 **/
	bool CDeusHexMachinaWindow::ShowTabContextMenu( INT _iTab, INT _iX, INT _iY ) {
		auto ptTab = Tab();
		if ( !ptTab || m_vTabs.empty() ) { return false; }
		const int iTab = _iTab;
		if ( iTab < 0 || size_t( iTab ) >= m_vTabs.size() ) { return false; }
		if ( ptTab->GetCurSel() != iTab ) {
			ptTab->SetCurSel( iTab );
			TabSelChanged( ptTab, iTab, nullptr );
		}

		LSW_MENU_ITEM miMenuBar[] = {
			//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen																bSkip	aHotkey
			{ FALSE,		Layout::MX_M_FILE_CLOSE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_74D51E55__Close, _LEN_74D51E55 ),								FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'W', Layout::MX_M_FILE_CLOSE } },
			{ FALSE,		Layout::MX_M_FILE_CLOSE_ALL_EXCEPT,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2437A9AB_Close_All_E_xcept_This, _LEN_2437A9AB ),								FALSE },
			{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
			{ FALSE,		Layout::MX_M_FILE_SAVE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5CB36745__Save, _LEN_5CB36745 ),								FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'S', Layout::MX_M_FILE_SAVE } },
			{ FALSE,		Layout::MX_M_FILE_SAVE_AS,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_034D4A63_Save__As___, _LEN_034D4A63 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'S', Layout::MX_M_FILE_SAVE_AS } },
			{ FALSE,		Layout::MX_M_FILE_RENAME_FILE,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C5BD4991__Rename_File___, _LEN_C5BD4991 ),						FALSE },
			{ FALSE,		Layout::MX_M_FILE_EXPORT_HEX,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_33C7BDA7__Export_Hex___, _LEN_33C7BDA7 ),						FALSE },
			{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
			{ FALSE,		Layout::MX_M_FILE_COPY_FILE_PATH,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AD36D31B_Copy_File__Path, _LEN_AD36D31B ),										FALSE },
			{ FALSE,		Layout::MX_M_FILE_COPY_FILE_NAME,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F8412612_Copy_File__Name, _LEN_F8412612 ),										FALSE },
			{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
			{ FALSE,		Layout::MX_M_EDIT_READ_ONLY,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_03A5AEDB_Read__Only, _LEN_03A5AEDB ),							FALSE },
			{ FALSE,		Layout::MX_M_EDIT_KEEP_FILE_TIME,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_381FB8E7__Keep_File_Time, _LEN_381FB8E7 ),						FALSE },
			{ TRUE,			0,												FALSE,		FALSE,		FALSE,		nullptr,  0,																	FALSE },
			{ FALSE,		Layout::MX_M_EDIT_PROPERTIES,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CB94BF68_Prop_erties, _LEN_CB94BF68 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_RETURN, Layout::MX_M_EDIT_PROPERTIES } },
		};
		const LSW_MENU_LAYOUT miMenus[] = {
			{
				MX_M_CONTEXT_MENU,
				0,
				0,
				std::size( miMenuBar ),
				miMenuBar
			},
		};
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		return plmLayout->CreatePopupMenuEx( this, miMenus, std::size( miMenus ), _iX, _iY );
	}

	// WM_CLOSE.
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::Close() {
		// Modified files are offered to be saved first; cancelling keeps the window open.
		if ( !QueryCloseAll() ) { return LSW_H_HANDLED; }
		CaptureUiState();
		::DestroyWindow( Wnd() );
		return LSW_H_HANDLED;
	}

	// WM_ERASEBKGND.
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::EraseBkgnd( HDC _hDc ) {
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_SETFOCUS.
	 * \brief Notified when the window receives keyboard focus.
	 *
	 * \param _hPrevFocus The window that previously had focus.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::SetFocus( HWND _hPrevFocus ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return LSW_H_CONTINUE; }
		phecControl->CHexEditorControl::SetFocus( _hPrevFocus );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_KILLFOCUS.
	 * \brief Notified when the window loses keyboard focus.
	 *
	 * \param _hNewFocus The window receiving focus (may be NULL).
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::KillFocus( HWND _hNewFocus ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return LSW_H_CONTINUE; }
		phecControl->CHexEditorControl::KillFocus( _hNewFocus );
		return LSW_H_CONTINUE;
	}

	/**
	 * Notification for when a child tab changes its selection.
	 * 
	 * \param param _pwTab Pointer to the tab control.
	 * \param _iTab Zero-based tab index that was selected.
	 * \param _lpnHdr Contains information about the notification message.
	 */
	void CDeusHexMachinaWindow::TabSelChanged( CWidget * _pwTab, int _iTab, LPNMHDR _lpnHdr ) {
		static_cast<void>(_pwTab);
		static_cast<void>(_iTab);
		static_cast<void>(_lpnHdr);
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( L"", false, 0 );
		UpdateStatusBar_Endian();
		UpdateStatusBar_CharSet();
		UpdateStatusBar_ViewType();
		UpdateStatusBar_Size();
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_InsertOverwrite();
		UpdateToolBar();
		UpdateEmulatorBar();
	}

	/**
	 * The WM_KEYDOWN handler.
	 *
	 * \param _uiKeyCode The virtual-key code of the nonsystem key.
	 * \param _uiFlags The repeat count, scan code, extended-key flag, context code, previous key-state flag, and transition-state flag.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::KeyDown( UINT _uiKeyCode, UINT _uiFlags ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return LSW_H_CONTINUE; }
		return phecControl->KeyDown( _uiKeyCode, _uiFlags );
	}

	// Gets the status bar.
	CStatusBar * CDeusHexMachinaWindow::StatusBar() {
		return static_cast<CStatusBar *>(FindChild( Layout::MX_W_STATUSBAR ));
	}

	// Gets the status bar.
	const CStatusBar * CDeusHexMachinaWindow::StatusBar() const {
		return static_cast<const CStatusBar *>(FindChild( Layout::MX_W_STATUSBAR ));
	}

	// Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
	const LSW_RECT CDeusHexMachinaWindow::VirtualClientRect( const CWidget * pwChild ) const {
		LSW_RECT rTemp = ClientRect( this );
		const CRebar * plvRebar = static_cast<const CRebar *>(FindChild( Layout::MX_W_REBAR0 ));
		if ( plvRebar ) {
			LSW_RECT rRebar = plvRebar->ClientRect( this );
			rTemp.top += rRebar.Height();
		}

		const CStatusBar * psbStatus = StatusBar();
		if ( psbStatus ) {
			LSW_RECT rStatus = psbStatus->ClientRect( this );
			rTemp.bottom -= rStatus.Height();
		}
		if ( m_pebEmulatorBar && pwChild != m_pebEmulatorBar && m_pebEmulatorBar->Mode() != CEmulatorBar::MX_M_HIDDEN ) {
			rTemp.top += m_pebEmulatorBar->PreferredHeight();
		}
		return rTemp;
	}

	/**
	 * WM_SIZE.  Places the emulator band before the other children are laid out.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width of the client area.
	 * \param _lHeight The new height of the client area.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) {
		PlaceEmulatorBar();
		return CMainWindow::Size( _wParam, _lWidth, _lHeight );
	}

	// Informs tha a child tab closed one of it headers.
	void CDeusHexMachinaWindow::ChildTabClosed( CWidget * _pwChild, INT _iTab ) {
		if ( _pwChild == Tab() ) {
			if ( _iTab < m_vTabs.size() ) {
				//delete m_vTabs[_iTab].pheiInterface;
				// Clipboards that refer to the data are rendered or released, so that the file is really closed.
				CCopyPasteManager::ReleaseInterface( m_vTabs[_iTab].pheiInterface.get() );
				// Find results and a locked Find range of the closed data are dropped.
				m_frFindResults.RemoveSource( m_vTabs[_iTab].pheiInterface.get() );
				++m_ui64BookmarksRevision;
				if ( m_pheiFindLock == m_vTabs[_iTab].pheiInterface.get() ) {
					m_pheiFindLock = nullptr;
					m_fpFindParms.bLockToSelection = false;
				}
				m_vTabs.erase( m_vTabs.begin() + _iTab );
			}
			auto ptTab = Tab();
			if ( ptTab ) { TabSelChanged( ptTab, ptTab->GetCurSel(), nullptr ); }
		}
	}

	/**
	 * Creates a new, untitled file in a new tab.
	 *
	 * \param _nfType The kind of file.
	 * \return Returns true if the file was created.
	 **/
	bool CDeusHexMachinaWindow::NewFile( MX_NEW_FILE _nfType ) {
		struct MX_NEW_TYPE {
			MX_NEW_FILE								nfType;
			CHexEditorControl::MX_EDIT_AS			eaEditAs;
			bool									bSetCharSet;
			CCharSets::MX_CHAR_SETS					csCharSet;
			const char *							pcExt;					// Encrypted.
			size_t									sExtLen;
		};
		static const MX_NEW_TYPE ntTypes[] = {
			{ MX_NF_TEXT,		CHexEditorControl::MX_EA_TEXT,		false,	CCharSets::MX_CS_ASCII,		_T_LEN_82DF8146__txt },
			{ MX_NF_HEX,		CHexEditorControl::MX_EA_HEX,		false,	CCharSets::MX_CS_ASCII,		_T_LEN_34CF84EE__bin },
			{ MX_NF_UNICODE,	CHexEditorControl::MX_EA_UTF16,		true,	CCharSets::MX_CS_UNICODE,	_T_LEN_82DF8146__txt },
			{ MX_NF_UTF8,		CHexEditorControl::MX_EA_UTF8,		true,	CCharSets::MX_CS_UTF8,		_T_LEN_82DF8146__txt },
			{ MX_NF_C,			CHexEditorControl::MX_EA_CODE,		false,	CCharSets::MX_CS_ASCII,		_T_LEN_54027AA2__cpp },
			{ MX_NF_HTML,		CHexEditorControl::MX_EA_TAGGED,	false,	CCharSets::MX_CS_ASCII,		_T_LEN_81EE4181__html },
			{ MX_NF_PHP,		CHexEditorControl::MX_EA_CODE,		false,	CCharSets::MX_CS_ASCII,		_T_LEN_C879FFD2__php },
			{ MX_NF_XML,		CHexEditorControl::MX_EA_TAGGED,	false,	CCharSets::MX_CS_ASCII,		_T_LEN_AF1C0660__xml },
		};
		const MX_NEW_TYPE * pntType = nullptr;
		for ( const auto &ntThis : ntTypes ) {
			if ( ntThis.nfType == _nfType ) { pntType = &ntThis; }
		}
		if ( !pntType ) { return false; }

		try {
			// "Untitled1.txt", "Untitled2.bin", etc.
			std::wstring wsName = _DEC_WS_503970B4_Untitled;
			wsName += std::to_wstring( ++m_ui32Untitled );
			wsName += mx::CStringDecoder::DecodeToWString( pntType->pcExt, pntType->sExtLen );

			// A UTF-16 file starts with its byte-order mark, so that it is recognized as UTF-16 when opened again.
			CHexEditorInterface::CBuffer bInitial;
			if ( _nfType == MX_NF_UNICODE ) { bInitial = { 0xFF, 0xFE }; }

			std::shared_ptr<CHexEditorInterface> spInterface;
			{
				std::unique_ptr<CHexEditorFile> upIfc( new( std::nothrow ) CHexEditorFile() );
				if ( !upIfc || !upIfc->CreateNew( wsName, bInitial ) ) {
					SetStatusBarText( _DEC_WS_A77664BF_Failed_to_save_the_file_.c_str(), true );
					return false;
				}
				spInterface = std::shared_ptr<CHexEditorInterface>( upIfc.release() );
			}
			if ( !AddTab( spInterface ) ) { return false; }

			// AddTab() selects the new tab.
			auto phecControl = CurrentEditor();
			if ( phecControl ) {
				phecControl->SetViewType( pntType->eaEditAs );
				if ( pntType->bSetCharSet ) { phecControl->SetCharacterSet( pntType->csCharSet ); }
				UpdateStatusBar_ViewType();
				UpdateStatusBar_CharSet();
			}
			m_nfLastNew = _nfType;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Performs a Save As operation on the current file.
	 **/
	void CDeusHexMachinaWindow::SaveAs() {
		if ( CurrentFile() ) { SaveTab( CurrentTab(), true ); }
	}

	/**
	 * Performs a Save operation on the current file (Save As if it has never been saved).
	 **/
	void CDeusHexMachinaWindow::Save() {
		if ( CanSave() ) { SaveTab( CurrentTab(), false ); }
	}

	/**
	 * Saves a file.  An untitled file, or Save As, asks for a path.  A read-only file can only be saved under another name, after
	 *	which the tab edits the new file.
	 *
	 * \param _sIdx The tab.
	 * \param _bAs If true, asks for a new path (Save As).
	 * \return Returns true if the file was saved; false if it failed or was cancelled.
	 **/
	bool CDeusHexMachinaWindow::SaveTab( size_t _sIdx, bool _bAs ) {
		CHexEditorFile * phefFile = FileAt( _sIdx );
		if ( !phefFile ) { return false; }
		try {
			// Real-time edits still being collected become their Undo item first, so that the saved state is a whole one.
			if ( m_vTabs[_sIdx].phecWidget ) { m_vTabs[_sIdx].phecWidget->FlushRealTimeUndo(); }

			const bool bReadOnly = phefFile->ReadOnly();
			std::filesystem::path pDst = phefFile->Path();
			if ( _bAs || phefFile->IsUntitled() ) {
				const std::filesystem::path pSuggest = phefFile->IsUntitled() ? std::filesystem::path( static_cast<const std::wstring &>(phefFile->DisplayName()) ) : phefFile->Path();
				if ( !AskSavePath( _DEC_WS_2EB0FAD7_Save_As.c_str(), pSuggest, true, pDst ) ) { return false; }
			}

			std::error_code ecError;
			const bool bSelf = !phefFile->IsUntitled() && std::filesystem::equivalent( pDst, phefFile->Path(), ecError ) && !ecError;
			if ( bReadOnly && (bSelf || !(_bAs || phefFile->IsUntitled())) ) {
				FileError( _DEC_WS_A77664BF_Failed_to_save_the_file_, pDst, ERROR_FILE_READ_ONLY );
				return false;
			}
			if ( IsOpenInTab( pDst, _sIdx ) ) {
				lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_88F67A0C_That_file_is_open_in_the_Hex_Editor___Close_it_first_.c_str() );
				return false;
			}

			DWORD dwError = ERROR_SUCCESS;
			if ( bReadOnly ) {
				// The read-only file cannot be edited, so after writing the copy the tab edits the copy.
				auto fWrite = [phefFile]( HANDLE _hFile, DWORD &_dwErr ) -> bool { return phefFile->WriteRange( _hFile, 0, phefFile->Size(), _dwErr ); };
				if ( !CLargeCoWFileWindow::WriteThenReplace( pDst, fWrite, dwError ) ) {
					FileError( _DEC_WS_A77664BF_Failed_to_save_the_file_, pDst, dwError );
					return false;
				}
				if ( !ReopenTab( _sIdx, pDst ) ) { return false; }
			}
			else {
				// Keep File Time: the file's times from before the save are put back afterwards.
				WIN32_FILE_ATTRIBUTE_DATA fadOld {};
				const bool bKeepTime = bSelf && phefFile->KeepFileTime() &&
					::GetFileAttributesExW( pDst.c_str(), GetFileExInfoStandard, &fadOld );
				if ( !phefFile->SaveTo( pDst, dwError ) ) {
					FileError( _DEC_WS_A77664BF_Failed_to_save_the_file_, pDst, dwError );
					return false;
				}
				if ( bKeepTime ) {
					HANDLE hFile = ::CreateFileW( pDst.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
						nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
					if ( hFile != INVALID_HANDLE_VALUE ) {
						::SetFileTime( hFile, &fadOld.ftCreationTime, nullptr, &fadOld.ftLastWriteTime );
						::CloseHandle( hFile );
					}
				}
				UpdateTabText( _sIdx );
			}

			if ( m_pmhMemHack && pDst.has_parent_path() ) {
				auto oOptions = m_pmhMemHack->Options();
				oOptions.heHexEditorOptions.wsLastOpenFileDirectory = pDst.parent_path().generic_wstring();
				m_pmhMemHack->SetOptions( oOptions );
			}
			if ( m_pmhMemHack ) { m_pmhMemHack->UiState().AddRecentFile( pDst.wstring() ); }
			SetStatusBarText( (_DEC_WS_678A7FB8_Saved__ + pDst.generic_wstring()).c_str(), false );
			UpdateToolBar();
			return true;
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
			return false;
		}
	}

	/**
	 * Writes a copy of the current file without changing which file is being edited.
	 **/
	void CDeusHexMachinaWindow::SaveACopy() {
		const size_t sIdx = CurrentTab();
		CHexEditorFile * phefFile = FileAt( sIdx );
		if ( !phefFile ) { return; }
		try {
			std::filesystem::path pDst;
			const std::filesystem::path pSuggest = phefFile->IsUntitled() ? std::filesystem::path( static_cast<const std::wstring &>(phefFile->DisplayName()) ) : phefFile->Path();
			if ( !AskSavePath( _DEC_WS_AE5470C0_Save_a_Copy.c_str(), pSuggest, true, pDst ) ) { return; }
			// A copy over the file itself is just a save.
			std::error_code ecError;
			if ( !phefFile->IsUntitled() && std::filesystem::equivalent( pDst, phefFile->Path(), ecError ) && !ecError ) {
				SaveTab( sIdx, false );
				return;
			}
			if ( IsOpenInTab( pDst, SIZE_MAX ) ) {
				lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_88F67A0C_That_file_is_open_in_the_Hex_Editor___Close_it_first_.c_str() );
				return;
			}
			DWORD dwError = ERROR_SUCCESS;
			auto fWrite = [phefFile]( HANDLE _hFile, DWORD &_dwErr ) -> bool { return phefFile->WriteRange( _hFile, 0, phefFile->Size(), _dwErr ); };
			if ( !CLargeCoWFileWindow::WriteThenReplace( pDst, fWrite, dwError ) ) {
				FileError( _DEC_WS_A77664BF_Failed_to_save_the_file_, pDst, dwError );
				return;
			}
			SetStatusBarText( (_DEC_WS_678A7FB8_Saved__ + pDst.generic_wstring()).c_str(), false );
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Writes the selected bytes (a file's or a process's) to a new file.
	 **/
	void CDeusHexMachinaWindow::SaveSelection() {
		const size_t sIdx = CurrentTab();
		auto phecControl = CurrentEditor();
		if ( !phecControl || sIdx >= m_vTabs.size() || !phecControl->HasSelection() ) { return; }
		CHexEditorInterface * pheiSource = m_vTabs[sIdx].pheiInterface.get();
		if ( !pheiSource ) { return; }
		try {
			phecControl->FlushRealTimeUndo();
			// The selection's address and size are added to the name: "name_00001000_00000200.ext".
			constexpr uint64_t ui64Group = 64ULL * 1024ULL;
			uint64_t ui64Total = 0;
			{
				std::vector<MX_SEL_RANGE> vRanges;
				for ( uint64_t I = 0; ; ++I ) {
					if ( !phecControl->GatherSelection( vRanges, ui64Group, I ) ) { throw std::bad_alloc(); }
					if ( vRanges.empty() ) { break; }
					for ( const auto &srThis : vRanges ) {
						if ( srThis.ui64Start < pheiSource->Size() ) { ui64Total += std::min( srThis.ui64Size, pheiSource->Size() - srThis.ui64Start ); }
					}
				}
			}
			std::wstring wsName;
			std::wstring wsExt;
			std::filesystem::path pDir;
			if ( CHexEditorFile * phefFile = FileAt( sIdx ) ) {
				const std::filesystem::path pName( static_cast<const std::wstring &>(phefFile->DisplayName()) );
				wsName = pName.stem().wstring();
				wsExt = pName.extension().wstring();
				if ( phefFile->Path().has_parent_path() ) { pDir = phefFile->Path().parent_path(); }
			}
			else {
				// A process: its name, without anything a file name cannot hold.
				wsName = pheiSource->TabString();
				wsExt = _DEC_WS_34CF84EE__bin;
				const CSecureWString swsBad = _DEC_WS_8A350921____________;
				for ( auto &wcThis : wsName ) {
					if ( wcThis < L' ' || swsBad.find( wcThis ) != std::wstring::npos ) { wcThis = L'_'; }
				}
				while ( wsName.size() && (wsName.back() == L' ' || wsName.back() == L'.') ) { wsName.pop_back(); }
				if ( wsName.empty() ) { wsName = _DEC_WS_EDC13103_Memory; }
			}
			wchar_t wszRange[64];
			::swprintf_s( wszRange, _DEC_WS_BE34A111____8llX___8llX.c_str(), static_cast<unsigned long long>(phecControl->SelectionStart()), static_cast<unsigned long long>(ui64Total) );
			wsName += wszRange;
			wsName += wsExt;

			std::filesystem::path pDst;
			if ( !AskSavePath( _DEC_WS_0E40133E_Save_Selection.c_str(), pDir.empty() ? std::filesystem::path( wsName ) : pDir / wsName, true, pDst ) ) { return; }
			if ( IsOpenInTab( pDst, SIZE_MAX ) ) {
				lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_88F67A0C_That_file_is_open_in_the_Hex_Editor___Close_it_first_.c_str() );
				return;
			}
			DWORD dwError = ERROR_SUCCESS;
			auto fGather = [phecControl, ui64Group]( std::vector<MX_SEL_RANGE> &_vRanges, uint64_t _ui64Idx ) -> bool {
				return phecControl->GatherSelection( _vRanges, ui64Group, _ui64Idx );
			};
			if ( !WriteRangesTo( pheiSource, fGather, pDst, dwError ) ) {
				FileError( _DEC_WS_A77664BF_Failed_to_save_the_file_, pDst, dwError );
				return;
			}
			SetStatusBarText( (_DEC_WS_678A7FB8_Saved__ + pDst.generic_wstring()).c_str(), false );
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Saves every modified file (read-only files are skipped).
	 **/
	void CDeusHexMachinaWindow::SaveAll() {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			CHexEditorFile * phefFile = FileAt( I );
			if ( !phefFile || phefFile->ReadOnly() ) { continue; }
			if ( m_vTabs[I].phecWidget ) { m_vTabs[I].phecWidget->FlushRealTimeUndo(); }
			if ( !phefFile->IsModified() ) { continue; }
			// An untitled file asks for its name; cancelling it skips only that file.
			SaveTab( I, false );
		}
	}

	/**
	 * Discards the current file's unsaved changes and reloads it from disk.
	 **/
	void CDeusHexMachinaWindow::RevertRefresh() {
		const size_t sIdx = CurrentTab();
		CHexEditorFile * phefFile = FileAt( sIdx );
		if ( !phefFile || phefFile->IsUntitled() ) { return; }
		try {
			if ( m_vTabs[sIdx].phecWidget ) { m_vTabs[sIdx].phecWidget->FlushRealTimeUndo(); }
			const std::filesystem::path pPath = phefFile->Path();
			if ( phefFile->IsModified() ) {
				const std::wstring wsMsg = _DEC_WS_B2D793C8_Discard_all_unsaved_changes_and_reload_the_file_from_disk_ + _DEC_WS_2BB8AB61__r_n_r_n + pPath.generic_wstring();
				if ( ::MessageBoxW( Wnd(), wsMsg.c_str(), _DEC_WS_A303F04B_Revert_Refresh.c_str(), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 ) != IDYES ) { return; }
			}
			// The tab's settings stay as they were.
			const bool bReadOnlyMode = phefFile->ReadOnlyMode();
			const bool bKeepFileTime = phefFile->KeepFileTime();
			if ( ReopenTab( sIdx, pPath ) ) {
				if ( CHexEditorFile * phefNew = FileAt( sIdx ) ) {
					phefNew->SetReadOnlyMode( bReadOnlyMode );
					phefNew->SetKeepFileTime( bKeepFileTime );
					UpdateTabText( sIdx );
					UpdateStatusBar_InsertOverwrite();
				}
				SetStatusBarText( (_DEC_WS_EC777104_Reverted__ + pPath.generic_wstring()).c_str(), false );
			}
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Renames the current file on disk.
	 **/
	void CDeusHexMachinaWindow::RenameFile() {
		const size_t sIdx = CurrentTab();
		CHexEditorFile * phefFile = FileAt( sIdx );
		if ( !phefFile || phefFile->IsUntitled() ) { return; }
		try {
			const std::filesystem::path pOld = phefFile->Path();
			std::filesystem::path pDst;
			if ( !AskSavePath( _DEC_WS_8A0B3AD4_Rename_File.c_str(), pOld, false, pDst ) ) { return; }
			std::error_code ecError;
			// Only a change of case may use the name of an existing file (the file itself).
			if ( std::filesystem::exists( pDst, ecError ) && !(std::filesystem::equivalent( pDst, pOld, ecError ) && !ecError) ) {
				lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_4E7D86AC_A_file_with_that_name_already_exists_.c_str(), _DEC_WS_8A0B3AD4_Rename_File.c_str() );
				return;
			}
			DWORD dwError = ERROR_SUCCESS;
			if ( !phefFile->Rename( pDst, dwError ) ) {
				FileError( _DEC_WS_7A9C5609_Failed_to_rename_the_file_, pOld, dwError );
				return;
			}
			UpdateTabText( sIdx );
			SetStatusBarText( (_DEC_WS_77F568A5_Renamed_to__ + pDst.generic_wstring()).c_str(), false );
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Closes the current file and permanently deletes it from disk.
	 **/
	void CDeusHexMachinaWindow::DeleteCurrentFile() {
		const size_t sIdx = CurrentTab();
		CHexEditorFile * phefFile = FileAt( sIdx );
		if ( !phefFile || phefFile->IsUntitled() ) { return; }
		try {
			const std::filesystem::path pPath = phefFile->Path();
			const std::wstring wsMsg = _DEC_WS_146D99BE_Close_the_file_and_permanently_delete_it_from_disk___This_cannot_be_undone_ + _DEC_WS_2BB8AB61__r_n_r_n + pPath.generic_wstring();
			if ( ::MessageBoxW( Wnd(), wsMsg.c_str(), _DEC_WS_94B2CB3D_Delete_File.c_str(), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 ) != IDYES ) { return; }

			// Nothing may keep the file open: clipboards that refer to it are rendered or released, then the tab is closed.
			CCopyPasteManager::ReleaseInterface( m_vTabs[sIdx].pheiInterface.get() );
			RemoveTab( sIdx );
			if ( !::DeleteFileW( pPath.c_str() ) ) {
				FileError( _DEC_WS_7F4C7825_Failed_to_delete_the_file_, pPath, ::GetLastError() );
				return;
			}
			SetStatusBarText( (_DEC_WS_B8E08C71_Deleted__ + pPath.generic_wstring()).c_str(), false );
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Offers to save every modified file, as before closing them all.
	 *
	 * \return Returns false if the user cancelled (or a save failed), in which case nothing should be closed.
	 **/
	bool CDeusHexMachinaWindow::QueryCloseAll() {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			if ( !QueryCloseTab( I ) ) { return false; }
		}
		return true;
	}

	/**
	 * Offers to save a tab's file if it is modified, as before closing it.
	 *
	 * \param _sIdx The tab.
	 * \return Returns false if the user cancelled (or the save failed), in which case the tab should stay open.
	 **/
	bool CDeusHexMachinaWindow::QueryCloseTab( size_t _sIdx ) {
		CHexEditorFile * phefFile = FileAt( _sIdx );
		if ( !phefFile ) { return true; }
		if ( m_vTabs[_sIdx].phecWidget ) { m_vTabs[_sIdx].phecWidget->FlushRealTimeUndo(); }
		if ( !phefFile->IsModified() ) { return true; }
		try {
			// Show the file being asked about.
			auto ptTab = Tab();
			if ( ptTab && size_t( ptTab->GetCurSel() ) != _sIdx ) {
				ptTab->SetCurSel( int( _sIdx ) );
				TabSelChanged( ptTab, int( _sIdx ), nullptr );
			}
			const std::wstring wsMsg = _DEC_WS_B42F7DCB_Save_the_changes_to_this_file_ + _DEC_WS_2BB8AB61__r_n_r_n + std::wstring( phefFile->StatusString() );
			switch ( ::MessageBoxW( Wnd(), wsMsg.c_str(), _DEC_WS_3213087F_Unsaved_Changes.c_str(), MB_YESNOCANCEL | MB_ICONWARNING ) ) {
				case IDYES : { return SaveTab( _sIdx, false ); }
				case IDNO : { return true; }
				default : { return false; }
			}
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Closes a tab without asking anything.
	 *
	 * \param _sIdx The tab.
	 **/
	void CDeusHexMachinaWindow::RemoveTab( size_t _sIdx ) {
		auto ptTab = Tab();
		if ( !ptTab || _sIdx >= m_vTabs.size() ) { return; }
		CCopyPasteManager::ReleaseInterface( m_vTabs[_sIdx].pheiInterface.get() );
		// Find results and a locked Find range of the closed data are dropped.
		m_frFindResults.RemoveSource( m_vTabs[_sIdx].pheiInterface.get() );
		++m_ui64BookmarksRevision;
		if ( m_pheiFindLock == m_vTabs[_sIdx].pheiInterface.get() ) {
			m_pheiFindLock = nullptr;
			m_fpFindParms.bLockToSelection = false;
		}
		ptTab->DeleteItem( int( _sIdx ) );
		m_vTabs.erase( m_vTabs.begin() + _sIdx );
		TabSelChanged( ptTab, ptTab->GetCurSel(), nullptr );
	}

	/**
	 * Asked before a tab is closed with its close box.  Offers to save a modified file.
	 *
	 * \param _pwChild The tab control.
	 * \param _iTab The tab being closed.
	 * \return Returns false to keep the tab open.
	 */
	bool CDeusHexMachinaWindow::ChildTabClosing( CWidget * _pwChild, INT _iTab ) {
		if ( _pwChild == Tab() && _iTab >= 0 ) { return QueryCloseTab( size_t( _iTab ) ); }
		return true;
	}

	/**
	 * Asked when a tab header is right-clicked (or its menu is opened with the keyboard).  Shows the tab's menu.
	 *
	 * \param _pwChild The tab control.
	 * \param _iTab The index of the tab whose menu is requested.
	 * \param _iX The horizontal position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \param _iY The vertical position of the cursor in screen coordinates, or -1 if the menu was opened with the keyboard.
	 * \return Returns true if a menu was shown.
	 */
	bool CDeusHexMachinaWindow::ChildTabContextMenu( CWidget * _pwChild, INT _iTab, INT _iX, INT _iY ) {
		if ( _pwChild && _pwChild == Tab() ) { return ShowTabContextMenu( _iTab, _iX, _iY ); }
		return false;
	}

	/**
	 * Gets the file being edited in a tab.
	 *
	 * \param _sIdx The tab.
	 * \return Returns the file, or nullptr if the tab does not exist or does not edit a file (a process).
	 **/
	CHexEditorFile * CDeusHexMachinaWindow::FileAt( size_t _sIdx ) {
		if ( _sIdx >= m_vTabs.size() || !m_vTabs[_sIdx].pheiInterface ) { return nullptr; }
		if ( m_vTabs[_sIdx].pheiInterface->Type() != CHexEditorInterface::MX_HET_FILE ) { return nullptr; }
		return static_cast<CHexEditorFile *>(m_vTabs[_sIdx].pheiInterface.get());
	}

	/**
	 * Gets the file being edited in the current tab.
	 *
	 * \return Returns the file, or nullptr if there is no tab or it does not edit a file (a process).
	 **/
	CHexEditorFile * CDeusHexMachinaWindow::CurrentFile() {
		return FileAt( CurrentTab() );
	}

	/**
	 * Gets the index of the current tab.
	 *
	 * \return Returns the index, or SIZE_MAX if there is no tab.
	 **/
	size_t CDeusHexMachinaWindow::CurrentTab() {
		auto ptTab = Tab();
		if ( !ptTab ) { return SIZE_MAX; }
		const int iSel = ptTab->GetCurSel();
		if ( iSel < 0 || size_t( iSel ) >= m_vTabs.size() ) { return SIZE_MAX; }
		return size_t( iSel );
	}

	/**
	 * Makes a tab edit a file freshly opened from disk in place of what it edits now (Revert/Refresh, or after saving a read-only
	 *	file under a new name).  The tab is closed if the file cannot be opened.
	 *
	 * \param _sIdx The tab.
	 * \param _pPath The file to open.
	 * \return Returns true if the file was opened.
	 **/
	bool CDeusHexMachinaWindow::ReopenTab( size_t _sIdx, const std::filesystem::path &_pPath ) {
		if ( _sIdx >= m_vTabs.size() ) { return false; }
		MX_HEX_TAB &htTab = m_vTabs[_sIdx];
		try {
			// The old file must be closed first, or the new one could only be opened read-only.  Clipboards that refer to it are
			//	rendered or released, and it is emptied (the control still refers to it until it is given the new one).
			CCopyPasteManager::ReleaseInterface( htTab.pheiInterface.get() );
			if ( htTab.pheiInterface && htTab.pheiInterface->Type() == CHexEditorInterface::MX_HET_FILE ) {
				static_cast<CHexEditorFile *>(htTab.pheiInterface.get())->Reset();
			}

			std::shared_ptr<CHexEditorInterface> spInterface;
			{
				std::unique_ptr<CHexEditorFile> upIfc( new( std::nothrow ) CHexEditorFile() );
				if ( !upIfc || !upIfc->SetFile( _pPath ) ) {
					FileError( _DEC_WS_A5900C55_Failed_to_reload_the_file_, _pPath, ::GetLastError() );
					RemoveTab( _sIdx );
					return false;
				}
				spInterface = std::shared_ptr<CHexEditorInterface>( upIfc.release() );
			}
			// The view keeps its place as far as the new data allows.
			const uint64_t ui64Caret = htTab.phecWidget ? htTab.phecWidget->SelectionStart() : 0;
			std::shared_ptr<CHexEditorInterface> spOld = std::move( htTab.pheiInterface );
			htTab.pheiInterface = spInterface;
			if ( htTab.phecWidget ) {
				htTab.phecWidget->SetStream( spInterface.get(), this );
				htTab.phecWidget->SetCaretAddr( std::min( ui64Caret, spInterface->Size() ), 0, false, true );
			}
			spOld.reset();
			RefreshFindColors();
			RefreshBookmarkColors( _sIdx );

			UpdateTabText( _sIdx );
			if ( _sIdx == CurrentTab() ) { TabSelChanged( Tab(), int( _sIdx ), nullptr ); }
			return true;
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
			return false;
		}
	}

	/**
	 * Updates a tab's text from its data source.
	 *
	 * \param _sIdx The tab.
	 **/
	void CDeusHexMachinaWindow::UpdateTabText( size_t _sIdx ) {
		auto ptTab = Tab();
		if ( !ptTab || _sIdx >= m_vTabs.size() || !m_vTabs[_sIdx].pheiInterface ) { return; }
		try {
			const CSecureWString swsName = m_vTabs[_sIdx].pheiInterface->TabString();
			ptTab->SetItemTextW( int( _sIdx ), swsName.c_str() );
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the process shown by a tab, through which its own memory or its emulated memory is shown.
	 *
	 * \param _sIdx The tab.
	 * \return Returns the process, or nullptr if the tab does not show a process.
	 **/
	CEmulatedProcess * CDeusHexMachinaWindow::TabProcess( size_t _sIdx ) {
		if ( _sIdx >= m_vTabs.size() || !m_vTabs[_sIdx].pheiInterface ) { return nullptr; }
		CHexEditorInterface * pheiInterface = m_vTabs[_sIdx].pheiInterface.get();
		switch ( pheiInterface->Type() ) {
			case CHexEditorInterface::MX_HET_PROCESS : { return &static_cast<CHexEditorProcess *>(pheiInterface)->Process(); }
			case CHexEditorInterface::MX_HET_CUR_PROCESS : { return &static_cast<CHexEditorCurProcess *>(pheiInterface)->Process(); }
			default : { return nullptr; }
		}
	}

	/**
	 * Determines whether a tab shows emulated memory.
	 *
	 * \param _sIdx The tab.
	 * \return Returns true if the tab's process is in emulation mode.
	 **/
	bool CDeusHexMachinaWindow::TabIsEmulated( size_t _sIdx ) {
		const CEmulatedProcess * pepProcess = TabProcess( _sIdx );
		return pepProcess && pepProcess->IsEmulated();
	}

	/**
	 * Gets the ID of the process shown by a tab.
	 *
	 * \param _sIdx The tab.
	 * \return Returns the process ID, or 0 if the tab does not show a process.
	 **/
	DWORD CDeusHexMachinaWindow::TabProcessId( size_t _sIdx ) {
		const CEmulatedProcess * pepProcess = TabProcess( _sIdx );
		return (pepProcess && pepProcess->ProcIsOpened()) ? pepProcess->ProcId() : 0;
	}

	/**
	 * Switches a tab between a process's own memory and its emulated memory.  Tabs that show the current process use the setting of all of
	 *	MHS X, so switching one of them switches MHS X.
	 *
	 * \param _sIdx The tab.
	 * \return Returns true if the tab was switched.
	 **/
	bool CDeusHexMachinaWindow::ToggleEmulatedMemory( size_t _sIdx ) {
		CEmulatedProcess * pepProcess = TabProcess( _sIdx );
		if ( !pepProcess || !m_vTabs[_sIdx].phecWidget ) { return false; }
		try {
			const bool bToEmulated = !pepProcess->IsEmulated();
			if ( bToEmulated && !pepProcess->ProcIsOpened() ) { return false; }
			CSecureWString swsError;
			bool bSwitched = false;
			{
				HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
				bSwitched = pepProcess->SetEmulated( bToEmulated, &swsError );
				::SetCursor( hOld );
			}
			if ( !bSwitched ) {
				lsw::CBase::MessageBoxError( Wnd(), swsError.c_str(), _DEC_WS_201878F1_Emulated_Memory.c_str() );
				UpdateEmulatorBar();
				return false;
			}
			ProcessEmulationChanged( pepProcess, false );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Makes every tab follow the emulation mode of its process (called when the mode of MHS X's process changes elsewhere).
	 **/
	void CDeusHexMachinaWindow::EmulationChanged() {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) { SyncTabEmulation( I, true ); }
		UpdateEmulatorBar();
		UpdateToolBar();
	}

	/**
	 * Updates the tabs that show a process after its emulation mode, region, or layout changed, and tells MHS X if the process is its own.
	 *
	 * \param _pepProcess The process.
	 * \param _bKeepPosition If true, the caret and scroll position are kept when only the layout changed.
	 **/
	void CDeusHexMachinaWindow::ProcessEmulationChanged( CEmulatedProcess * _pepProcess, bool _bKeepPosition ) {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			if ( TabProcess( I ) == _pepProcess ) { SyncTabEmulation( I, _bKeepPosition ); }
		}
		UpdateEmulatorBar();
		UpdateToolBar();
		if ( m_pmhMemHack && _pepProcess == &m_pmhMemHack->Process() && m_pmhMemHack->Window() ) {
			m_pmhMemHack->Window()->UpdateEmulationView();
		}
	}

	/**
	 * Makes a tab show what its process now reads: swaps in the bookmarks and colors of the other memory when the emulation mode changed,
	 *	or reloads the view when the layout of the emulated memory changed.
	 *
	 * \param _sIdx The tab.
	 * \param _bKeepPosition If true, the caret and scroll position are kept when only the layout changed.
	 **/
	void CDeusHexMachinaWindow::SyncTabEmulation( size_t _sIdx, bool _bKeepPosition ) {
		CEmulatedProcess * pepProcess = TabProcess( _sIdx );
		if ( !pepProcess || !m_vTabs[_sIdx].phecWidget ) { return; }
		MX_HEX_TAB & htTab = m_vTabs[_sIdx];
		const bool bEmulated = pepProcess->IsEmulated();
		const uint64_t ui64Layout = pepProcess->EmulatorLayout();
		if ( htTab.bEmulatedView == bEmulated ) {
			if ( ui64Layout != htTab.ui64Layout ) {
				if ( bEmulated ) { ReloadEmulatorView( _sIdx, _bKeepPosition ); }
				else { htTab.ui64Layout = ui64Layout; }
			}
			return;
		}
		CHexEditorInterface * pheiInterface = htTab.pheiInterface.get();
		CCopyPasteManager::ReleaseInterface( pheiInterface );
		m_frFindResults.RemoveSource( pheiInterface );
		++m_ui64BookmarksRevision;
		if ( m_pheiFindLock == pheiInterface ) {
			m_pheiFindLock = nullptr;
			m_fpFindParms.bLockToSelection = false;
		}
		std::swap( htTab.spColors, htTab.spOtherColors );
		std::swap( htTab.vBookmarks, htTab.vOtherBookmarks );
		try {
			if ( !htTab.spColors ) { htTab.spColors = std::make_shared<CAddressColors>(); }
		}
		catch ( ... ) {}
		htTab.bEmulatedView = bEmulated;
		htTab.ui64Layout = ui64Layout;
		htTab.phecWidget->SetStream( pheiInterface, this );
		if ( htTab.spColors ) { htTab.phecWidget->SetAddressColors( htTab.spColors ); }
		RefreshBookmarkColors( _sIdx );
		UpdateTabText( _sIdx );
		if ( _sIdx == CurrentTab() ) { TabSelChanged( Tab(), int( _sIdx ), nullptr ); }
	}

	/**
	 * Shows, hides, and updates the emulator band for the current tab.
	 **/
	void CDeusHexMachinaWindow::UpdateEmulatorBar() {
		if ( !m_pebEmulatorBar || !m_pebEmulatorBar->Wnd() ) { return; }
		const bool bWasShown = m_pebEmulatorBar->Mode() != CEmulatorBar::MX_M_HIDDEN;
		try {
			const size_t sIdx = CurrentTab();
			SyncTabEmulation( sIdx, true );
			CEmulatedProcess * pepProcess = TabProcess( sIdx );
			if ( pepProcess && pepProcess->IsEmulated() ) {
				std::shared_ptr<void> spKeepAlive;
				if ( m_vTabs[sIdx].pheiInterface->Type() == CHexEditorInterface::MX_HET_PROCESS ) { spKeepAlive = m_vTabs[sIdx].pheiInterface; }
				m_pebEmulatorBar->ShowEmulated( pepProcess, spKeepAlive );
				if ( m_vTabs[sIdx].phecWidget ) { m_pebEmulatorBar->SetCaret( m_vTabs[sIdx].phecWidget->GetSelctStartOrCaret() ); }
			}
			else if ( pepProcess && pepProcess->ProcIsOpened() && pepProcess->IsEmulator() ) {
				std::filesystem::path pPath;
				if ( !PropertiesPath( sIdx, pPath ) ) { pPath.clear(); }
				m_pebEmulatorBar->ShowOffer( CSecureWString( pPath.filename().wstring() ) );
			}
			else { m_pebEmulatorBar->HideBar(); }
		}
		catch ( ... ) { m_pebEmulatorBar->HideBar(); }
		const bool bShown = m_pebEmulatorBar->Mode() != CEmulatorBar::MX_M_HIDDEN;
		if ( bShown != bWasShown ) {
			::ShowWindow( m_pebEmulatorBar->Wnd(), bShown ? SW_SHOWNA : SW_HIDE );
			ForceSizeUpdate();
		}
		else if ( bShown ) { PlaceEmulatorBar(); }
	}

	/**
	 * Positions the emulator band below the rebar.
	 **/
	void CDeusHexMachinaWindow::PlaceEmulatorBar() {
		if ( !m_pebEmulatorBar || !m_pebEmulatorBar->Wnd() ) { return; }
		LSW_RECT rClient = ClientRect( this );
		const CRebar * plvRebar = static_cast<const CRebar *>(FindChild( Layout::MX_W_REBAR0 ));
		const int iTop = plvRebar ? int( plvRebar->ClientRect( this ).Height() ) : 0;
		const bool bShown = m_pebEmulatorBar->Mode() != CEmulatorBar::MX_M_HIDDEN;
		::SetWindowPos( m_pebEmulatorBar->Wnd(), NULL, 0, iTop, int( rClient.Width() ), bShown ? m_pebEmulatorBar->PreferredHeight() : 0, SWP_NOZORDER | SWP_NOACTIVATE );
	}

	/**
	 * Performs an action of the emulator band.
	 *
	 * \param _ui32Action The action (CEmulatorBar::MX_ACTIONS).
	 * \param _ui64Value The value of the action.
	 * \param _ui64Size The second value of the action.
	 **/
	void CDeusHexMachinaWindow::EmulatorAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sIdx = CurrentTab();
			CEmulatedProcess * pepProcess = TabProcess( sIdx );
			if ( !pepProcess ) { return; }
			switch ( _ui32Action ) {
				case CEmulatorBar::MX_A_VIEW_EMULATED : {
					if ( !pepProcess->IsEmulated() ) { ToggleEmulatedMemory( sIdx ); }
					break;
				}
				case CEmulatorBar::MX_A_VIEW_PROCESS : {
					if ( pepProcess->IsEmulated() ) { ToggleEmulatedMemory( sIdx ); }
					break;
				}
				case CEmulatorBar::MX_A_SELECT_VIEW : {
					const int32_t i32Region = int32_t( int64_t( _ui64Value ) );
					if ( !pepProcess->IsEmulated() || pepProcess->ActiveRegion() == i32Region ) { break; }
					if ( pepProcess->SetActiveRegion( i32Region ) ) { ProcessEmulationChanged( pepProcess, false ); }
					break;
				}
				case CEmulatorBar::MX_A_LAYOUT_CHANGED : {
					ProcessEmulationChanged( pepProcess, true );
					break;
				}
				case CEmulatorBar::MX_A_SET_RANGE : {
					const int32_t i32Region = pepProcess->ActiveRegion();
					if ( !pepProcess->IsEmulated() || i32Region == CProcess::MX_ALL_REGIONS ) { break; }
					if ( pepProcess->SetEmulatedRegionRange( uint32_t( i32Region ), _ui64Value, _ui64Size ) ) { ProcessEmulationChanged( pepProcess, false ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Makes a tab's control show its emulated memory again after the region or layout changed, discarding what depends on addresses.
	 *
	 * \param _sIdx The tab.
	 * \param _bKeepPosition If true, the caret and scroll position are kept; otherwise the view starts at the top.
	 **/
	void CDeusHexMachinaWindow::ReloadEmulatorView( size_t _sIdx, bool _bKeepPosition ) {
		if ( _sIdx >= m_vTabs.size() || !m_vTabs[_sIdx].phecWidget || !m_vTabs[_sIdx].pheiInterface ) { return; }
		MX_HEX_TAB & htTab = m_vTabs[_sIdx];
		const CEmulatedProcess * pepProcess = TabProcess( _sIdx );
		if ( pepProcess ) { htTab.ui64Layout = pepProcess->EmulatorLayout(); }
		CCopyPasteManager::ReleaseInterface( htTab.pheiInterface.get() );
		m_frFindResults.RemoveSource( htTab.pheiInterface.get() );
		if ( m_pheiFindLock == htTab.pheiInterface.get() ) {
			m_pheiFindLock = nullptr;
			m_fpFindParms.bLockToSelection = false;
		}
		if ( _bKeepPosition && htTab.phecWidget->GetSelctStartOrCaret() >= htTab.pheiInterface->Size() ) { _bKeepPosition = false; }
		if ( _bKeepPosition ) {
			const uint64_t ui64Size = htTab.pheiInterface->Size();
			htTab.vBookmarks.erase( std::remove_if( htTab.vBookmarks.begin(), htTab.vBookmarks.end(), [ui64Size]( const CBookmarks::MX_BOOKMARK &_bMark ) { return _bMark.ui64Start >= ui64Size; } ), htTab.vBookmarks.end() );
			htTab.phecWidget->RecalcAndInvalidate();
		}
		else {
			htTab.vBookmarks.clear();
			htTab.phecWidget->SetStream( htTab.pheiInterface.get(), this );
		}
		++m_ui64BookmarksRevision;
		RefreshBookmarkColors( _sIdx );
		UpdateTabText( _sIdx );
		if ( _sIdx == CurrentTab() ) { TabSelChanged( Tab(), int( _sIdx ), nullptr ); }
	}

	/**
	 * Enables and disables the toolbar buttons for the current tab.
	 **/
	void CDeusHexMachinaWindow::UpdateToolBar() {
		CToolBar * ptbToolBar = static_cast<CToolBar *>(FindChild( Layout::MX_W_TOOLBAR0 ));
		if ( !ptbToolBar ) { return; }
		const bool bFile = CurrentFile() != nullptr;
		const bool bTab = CurrentTab() != SIZE_MAX;
		auto phecControl = bTab ? CurrentEditor() : nullptr;
		const bool bSel = phecControl && phecControl->HasSelection();
		// The toolbar only redraws buttons whose state changes, so this is cheap enough to call on every caret move.
		ptbToolBar->EnableButton( Layout::MX_M_FILE_SAVE, CanSave() );
		ptbToolBar->EnableButton( Layout::MX_M_FILE_SAVE_AS, bFile );
		ptbToolBar->EnableButton( Layout::MX_M_FILE_SAVE_ALL, CanSaveAll() );
		ptbToolBar->EnableButton( Layout::MX_M_FILE_CLOSE, bTab );
		// Cut removes bytes, so it also needs a writable data source.
		ptbToolBar->EnableButton( Layout::MX_M_EDIT_CUT, bSel && phecControl->CanDelete() );
		ptbToolBar->EnableButton( Layout::MX_M_EDIT_COPY, bSel );
		ptbToolBar->EnableButton( Layout::MX_M_EDIT_PASTE, phecControl && phecControl->CanPaste() );
		ptbToolBar->EnableButton( Layout::MX_M_EDIT_UNDO, phecControl && phecControl->CanUndo() );
		ptbToolBar->EnableButton( Layout::MX_M_EDIT_REDO, phecControl && phecControl->CanRedo() );
		ptbToolBar->EnableButton( Layout::MX_M_FIND_FIND, phecControl != nullptr );
		ptbToolBar->EnableButton( Layout::MX_M_FIND_GOTO, phecControl != nullptr );
		ptbToolBar->EnableButton( Layout::MX_M_TOOLS_HISTOGRAM, phecControl != nullptr );
	}

	/**
	 * Determines whether the current file can be saved under its own name (it is a file, not read-only).
	 *
	 * \return Returns true if Save is available.
	 **/
	bool CDeusHexMachinaWindow::CanSave() {
		CHexEditorFile * phefFile = CurrentFile();
		return phefFile && !phefFile->ReadOnly();
	}

	/**
	 * Determines whether any open file can be saved (Save All).
	 *
	 * \return Returns true if at least one file is not read-only.
	 **/
	bool CDeusHexMachinaWindow::CanSaveAll() {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			CHexEditorFile * phefFile = FileAt( I );
			if ( phefFile && !phefFile->ReadOnly() ) { return true; }
		}
		return false;
	}

	/**
	 * Asks for the path of a file to write.
	 *
	 * \param _pwcTitle The title of the dialog.
	 * \param _pSuggested The path (or just the name) to suggest.
	 * \param _bOverwritePrompt If true, asks before an existing file is chosen.
	 * \param _pChosen Receives the chosen path.
	 * \return Returns true if a path was chosen.
	 **/
	bool CDeusHexMachinaWindow::AskSavePath( LPCWSTR _pwcTitle, const std::filesystem::path &_pSuggested, bool _bOverwritePrompt, std::filesystem::path &_pChosen ) {
		try {
			OPENFILENAMEW ofnSaveFile = { sizeof( ofnSaveFile ) };
			CSecureWString szFileName;
			szFileName.resize( 0xFFFF + 2 );
			const std::wstring wsName = _pSuggested.filename().wstring();
			std::memcpy( szFileName.data(), wsName.c_str(), std::min( wsName.size(), szFileName.size() - 2 ) * sizeof( wchar_t ) );

			std::wstring wsDir;
			if ( _pSuggested.has_parent_path() ) { wsDir = _pSuggested.parent_path().wstring(); }
			else if ( m_pmhMemHack ) { wsDir = m_pmhMemHack->Options().heHexEditorOptions.wsLastOpenFileDirectory; }

			CSecureWString wsFilter = _DEC_WS_6331FDE9_All_Files_______0____0;
			ofnSaveFile.hwndOwner = Wnd();
			ofnSaveFile.lpstrFilter = wsFilter.c_str();
			ofnSaveFile.lpstrFile = szFileName.data();
			ofnSaveFile.nMaxFile = DWORD( szFileName.size() );
			ofnSaveFile.lpstrTitle = _pwcTitle;
			ofnSaveFile.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOREADONLYRETURN | OFN_HIDEREADONLY | (_bOverwritePrompt ? OFN_OVERWRITEPROMPT : 0);
			ofnSaveFile.lpstrInitialDir = wsDir.size() ? wsDir.c_str() : nullptr;

			if ( !::GetSaveFileNameW( &ofnSaveFile ) ) { return false; }
			_pChosen = std::filesystem::path( ofnSaveFile.lpstrFile );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Determines whether a path is a file open in any tab (which must not be overwritten except by saving that tab).
	 *
	 * \param _pPath The path.
	 * \param _sSkip A tab to ignore, or SIZE_MAX.
	 * \return Returns true if another tab edits the file.
	 **/
	bool CDeusHexMachinaWindow::IsOpenInTab( const std::filesystem::path &_pPath, size_t _sSkip ) {
		std::error_code ecError;
		if ( !std::filesystem::exists( _pPath, ecError ) ) { return false; }
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			if ( I == _sSkip ) { continue; }
			CHexEditorFile * phefFile = FileAt( I );
			if ( !phefFile || phefFile->IsUntitled() ) { continue; }
			if ( std::filesystem::equivalent( _pPath, phefFile->Path(), ecError ) && !ecError ) { return true; }
		}
		return false;
	}

	/**
	 * Writes bytes read from a data source to a file (through a temporary file that then replaces it).
	 *
	 * \param _pheiSource The data source.
	 * \param _fGather Gets the ranges to write, a group at a time (filling an empty vector after the last group), in order.  Returns
	 *	false on a memory failure.
	 * \param _pDst The file to write.
	 * \param _dwError Receives the Windows error code on failure.
	 * \return Returns true if the file was written.
	 **/
	bool CDeusHexMachinaWindow::WriteRangesTo( CHexEditorInterface * _pheiSource, const std::function<bool ( std::vector<MX_SEL_RANGE> &, uint64_t )> &_fGather,
		const std::filesystem::path &_pDst, DWORD &_dwError ) {
		if ( !_pheiSource ) {
			_dwError = ERROR_INVALID_PARAMETER;
			return false;
		}
		auto fWrite = [&]( HANDLE _hFile, DWORD &_dwErr ) -> bool {
			try {
				constexpr uint64_t ui64Chunk = 8ULL * 1024ULL * 1024ULL;
				const uint64_t ui64Size = _pheiSource->Size();
				std::vector<MX_SEL_RANGE> vRanges;
				CHexEditorInterface::CBuffer bBuffer;
				for ( uint64_t G = 0; ; ++G ) {
					if ( !_fGather( vRanges, G ) ) {
						_dwErr = ERROR_NOT_ENOUGH_MEMORY;
						return false;
					}
					if ( vRanges.empty() ) { return true; }
					for ( const auto &srThis : vRanges ) {
						// Column selections can run past the end of the data.
						if ( srThis.ui64Start >= ui64Size ) { continue; }
						const uint64_t ui64End = srThis.ui64Start + std::min( srThis.ui64Size, ui64Size - srThis.ui64Start );
						for ( uint64_t A = srThis.ui64Start; A < ui64End; ) {
							const size_t sThis = size_t( std::min( ui64End - A, ui64Chunk ) );
							if ( !_pheiSource->Read( A, bBuffer, sThis ) || bBuffer.size() < sThis ) {
								_dwErr = ERROR_READ_FAULT;
								return false;
							}
							if ( !CLargeCoWFileWindow::WriteAll( _hFile, bBuffer.data(), sThis, _dwErr ) ) { return false; }
							A += sThis;
						}
					}
				}
			}
			catch ( ... ) {
				_dwErr = ERROR_NOT_ENOUGH_MEMORY;
				return false;
			}
		};
		return CLargeCoWFileWindow::WriteThenReplace( _pDst, fWrite, _dwError );
	}

	/**
	 * Shows an error about a file.
	 *
	 * \param _swsMsg What failed.
	 * \param _pPath The file.
	 * \param _dwError The Windows error code.
	 **/
	void CDeusHexMachinaWindow::FileError( const CSecureWString &_swsMsg, const std::filesystem::path &_pPath, DWORD _dwError ) {
		try {
			std::wstring wsText;
			lsw::CBase::AppendError( (std::wstring( _swsMsg ) + _DEC_WS_2BB8AB61__r_n_r_n + _pPath.generic_wstring()).c_str(), wsText, _dwError );
			lsw::CBase::MessageBoxError( Wnd(), wsText.c_str() );
			SetStatusBarText( _swsMsg.c_str(), true );
		}
		catch ( ... ) {}
	}

	// Performs an Open operation.
	void CDeusHexMachinaWindow::Open() {
		if ( m_pmhMemHack ) {
			try {
				OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
				CSecureWString szFileName;
				szFileName.resize( 0xFFFF + 2 );

				CSecureWString wsFilter = _DEC_WS_6331FDE9_All_Files_______0____0;
				ofnOpenFile.hwndOwner = Wnd();
				ofnOpenFile.lpstrFilter = wsFilter.c_str();
				ofnOpenFile.lpstrFile = szFileName.data();
				ofnOpenFile.nMaxFile = DWORD( szFileName.size() );
				ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST;
				ofnOpenFile.lpstrInitialDir = m_pmhMemHack->Options().heHexEditorOptions.wsLastOpenFileDirectory.c_str();

				if ( ::GetOpenFileNameW( &ofnOpenFile ) ) {
					auto oOptions = m_pmhMemHack->Options();
					oOptions.heHexEditorOptions.wsLastOpenFileDirectory = std::filesystem::path( ofnOpenFile.lpstrFile ).remove_filename().generic_wstring();
						
						
					auto pPath = std::filesystem::path( ofnOpenFile.lpstrFile );
					Open( pPath );
					//std::vector<CFoundAddressBase *> vAdded;
					//auto famMan = m_pmhMemHack->FoundAddressManager();
					//if ( !famMan->LoadSettings( pPath, ::_wcsicmp( pPath.extension().c_str(), L".json" ) == 0, MemHack(), vAdded ) ) {
					//	// Show error.
					//}
					//else {
					//	// Add them to the listview.
					//	for ( size_t I = 0; I < vAdded.size(); ++I ) {
					//		if ( !CUtilities::AddFoundAddressToTreeListView( ptTab, vAdded[I], nullptr ) ) {
					//			// If it couldn't be added to the tree then it can't be addressed.
					//			famMan->Delete( vAdded[I]->Id() );
					//		}
					//	}
					//}
					m_pmhMemHack->SetOptions( oOptions );
				}
			}
			catch ( ... ) {}
		}
	}

	// Performs an Open operation.
	void CDeusHexMachinaWindow::Open( const std::filesystem::path &_pPath ) {
		try {
			//auto wsTabname = _pPath.filename().generic_wstring();

			/*CHexEditorInterface * pheiInterface = new( std::nothrow ) CHexEditorFile();
			if ( !pheiInterface || !static_cast<CHexEditorFile*>(pheiInterface)->SetFile( _pPath ) ) {
				delete pheiInterface;
				return;
			}*/
			{
				std::error_code ecError;
				for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
					CHexEditorFile * phefFile = FileAt( I );
					if ( !phefFile || phefFile->IsUntitled() ) { continue; }
					if ( std::filesystem::equivalent( _pPath, phefFile->Path(), ecError ) && !ecError ) {
						auto ptTab = Tab();
						if ( ptTab ) {
							ptTab->SetCurSel( int( I ) );
							TabSelChanged( ptTab, int( I ), nullptr );
						}
						return;
					}
				}
			}

			std::shared_ptr<CHexEditorInterface> spInterface;
			DWORD dwWriteError = ERROR_SUCCESS;
			{
				std::unique_ptr<CHexEditorFile> upIfc( new( std::nothrow ) CHexEditorFile() );
				if ( !upIfc || !upIfc->SetFile( _pPath ) ) { return; }
				dwWriteError = upIfc->WriteOpenError();

				// Transfer ownership into shared_ptr<base>.
				spInterface = std::shared_ptr<CHexEditorInterface>( upIfc.release() );
			}

			const bool bAdded = AddTab( spInterface );
			if ( bAdded && m_pmhMemHack ) {
				std::error_code ecAbs;
				const std::filesystem::path pAbs = std::filesystem::absolute( _pPath, ecAbs );
				m_pmhMemHack->UiState().AddRecentFile( (ecAbs ? _pPath : pAbs).wstring() );
			}
			if ( bAdded && dwWriteError != ERROR_SUCCESS ) {
				// Say why the file is read-only.
				switch ( dwWriteError ) {
					case ERROR_SHARING_VIOLATION : {}					MX_FALLTHROUGH
					case ERROR_LOCK_VIOLATION : {
						SetStatusBarText( _DEC_WS_17C5E241_Opened_read_only__the_file_is_in_use_by_another_program_.c_str(), true );
						break;
					}
					case ERROR_ACCESS_DENIED : {}						MX_FALLTHROUGH
					case ERROR_WRITE_PROTECT : {
						SetStatusBarText( _DEC_WS_A963AFA9_Opened_read_only__write_access_to_the_file_was_denied_.c_str(), true );
						break;
					}
					default : {
						SetStatusBarText( _DEC_WS_C800688C_Opened_read_only__the_file_could_not_be_opened_for_writing_.c_str(), true );
					}
				}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Opens a file (or switches to its tab if it is already open), selects a range of bytes, scrolls to it, and brings the window to the front.
	 *
	 * \param _pPath The file.
	 * \param _ui64Start The first byte to select.
	 * \param _ui64Size The number of bytes to select.
	 * \return Returns true if the file is shown and the range was selected.
	 **/
	bool CDeusHexMachinaWindow::OpenAndSelect( const std::filesystem::path &_pPath, uint64_t _ui64Start, uint64_t _ui64Size ) {
		try {
			Open( _pPath );
			auto ptTab = Tab();
			if ( !ptTab ) { return false; }
			const int iSel = ptTab->GetCurSel();
			if ( iSel < 0 || size_t( iSel ) >= m_vTabs.size() ) { return false; }
			CHexEditorFile * phefFile = FileAt( size_t( iSel ) );
			if ( !phefFile || phefFile->IsUntitled() ) { return false; }
			std::error_code ecError;
			if ( !std::filesystem::equivalent( _pPath, phefFile->Path(), ecError ) || ecError ) { return false; }
			CHexEditorControl * phecControl = CurrentEditor();
			if ( !phecControl ) { return false; }

			if ( ::IsIconic( Wnd() ) ) { ::ShowWindow( Wnd(), SW_RESTORE ); }
			else if ( !::IsWindowVisible( Wnd() ) ) { ::ShowWindow( Wnd(), SW_SHOW ); }
			::SetForegroundWindow( Wnd() );

			if ( !phecControl->SelectRange( _ui64Start, _ui64Size ) ) { return false; }
			phecControl->EnsureVisible( _ui64Start );
			::SetFocus( phecControl->Wnd() );
			return true;
		}
		catch ( ... ) { return false; }
	}

	// Handles opening a process via the Open Process dialog (returns true if a process was actually opened).
	bool CDeusHexMachinaWindow::OpenProcess() {
		MX_OPTIONS oOptions = m_pmhMemHack->Options();
		oOptions.pmhMemHackObj = m_pmhMemHack;
		DWORD dwId = COpenProcessLayout::CreateOpenProcessDialog( this, &oOptions );
		if ( dwId != DWINVALID ) {
			// CProcess::MX_OPM_FIXED
			//
			// PROCESS_CREATE_THREAD: CreateThread()
			// PROCESS_DUP_HANDLE: DuplicateHandle()
			// PROCESS_VM_READ: ReadProcessMemory()
			// PROCESS_VM_WRITE: WriteProcessMemory()
			// PROCESS_VM_OPERATION: VirtualProtectEx(), WriteProcessMemory()
			// PROCESS_QUERY_INFORMATION: OpenProcessToken(), GetProcessMemoryInfo(), GetExitCodeProcess(), GetPriorityClass(), IsProcessInJob(), QueryFullProcessImageNameW()
			// PROCESS_QUERY_LIMITED_INFORMATION: GetProcessMemoryInfo(), GetExitCodeProcess(), GetPriorityClass(), IsProcessInJob(), QueryFullProcessImageNameW()
			// PROCESS_SUSPEND_RESUME: NtSuspendProcess(), NtResumeProcess()
			// PROCESS_TERMINATE: TerminateProcess()
			// SYNCHRONIZE: SignalObjectAndWait(), WaitForSingleObject(), WaitForSingleObjectEx(), WaitForMultipleObjects(), WaitForMultipleObjectsEx(), MsgWaitForMultipleObjects(), MsgWaitForMultipleObjectsEx(), etc.

			try {
				//CHexEditorInterface * pheiInterface = new( std::nothrow ) CHexEditorProcess();
				//if ( !pheiInterface /*|| !static_cast<CHexEditorProcess*>(pheiInterface)->SetFile( _pPath )*/ ) {
				//	return false;
				//}
				std::shared_ptr<CHexEditorInterface> spInterface;
				{
					std::unique_ptr<CHexEditorInterface> upIfc( new( std::nothrow ) CHexEditorProcess() );
					if ( !upIfc ) { return false; }

					// Transfer ownership into shared_ptr<base>.
					spInterface = std::shared_ptr<CHexEditorInterface>( upIfc.release() );
				}

				DWORD dwAttempts[] = {
					PROCESS_CREATE_THREAD |											// The full range of what we might want to do.
						PROCESS_VM_READ | PROCESS_VM_WRITE |
						PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION |
						PROCESS_SUSPEND_RESUME,
					PROCESS_CREATE_THREAD |											// Maybe we can live without suspending the process.
						PROCESS_VM_READ | PROCESS_VM_WRITE |
						PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,

					PROCESS_QUERY_INFORMATION,										// The bare minimum.
					/*PROCESS_CREATE_THREAD |											// Maybe we can live without suspending the process.
						PROCESS_VM_READ | PROCESS_VM_WRITE |
						PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,*/
				};
				for ( size_t I = 0; I < std::size( dwAttempts ); ++I ) {
					if ( static_cast<CHexEditorProcess *>(spInterface.get())->SetProcess( dwId, CProcess::MX_OPM_FIXED, dwAttempts[I] ) ) {
						break;
					}
				}
				if ( !static_cast<CHexEditorProcess *>(spInterface.get())->Process().ProcIsOpened() ) {
					//delete pheiInterface;
					return false;
				}

				return AddTab( spInterface );
			}
			catch ( ... ) {}
		}
		return false;
	}

	// Handles opening the current process (opens the Open Process dialog if necessary) (returns true if a process was actually opened).
	bool CDeusHexMachinaWindow::OpenCurProcess( uint64_t _ui64StartAddress ) {
		if ( !m_pmhMemHack->Process().ProcIsOpened() ) {
			if ( !CBase::PromptYesNo( Wnd(), _DEC_WS_A4FA31FF_No_process_has_been_opened__r_nOpen_a_process_now_.c_str(),
				_DEC_WS_8C0AA5EB_No_Process_Opened.c_str() ) ) { return 0; }
			if ( !m_pmhMemHack->Window()->OpenProcess() ) { return 0; }
		}
		// Should not be possible, but just one last check.
		if ( !m_pmhMemHack->Process().ProcIsOpened() ) { return 0; }

		try {
			/*CHexEditorInterface * pheiInterface = new( std::nothrow ) CHexEditorCurProcess( m_pmhMemHack->Process() );
			if ( !pheiInterface ) {
				return false;
			}*/
			std::shared_ptr<CHexEditorInterface> spInterface;
			{
				std::unique_ptr<CHexEditorInterface> upIfc( new( std::nothrow ) CHexEditorCurProcess( m_pmhMemHack->Process() ) );
				if ( !upIfc ) { return false; }

				// Transfer ownership into shared_ptr<base>.
				spInterface = std::shared_ptr<CHexEditorInterface>( upIfc.release() );
				spInterface->SetDefaultAddress( _ui64StartAddress );
			}
			if ( !static_cast<CHexEditorCurProcess *>(spInterface.get())->Process().ProcIsOpened() ) {
				//delete pheiInterface;
				return false;
			}

			return AddTab( spInterface );
		}
		catch ( ... ) {}
		return false;
	}

	/**
	 * Shows MHS X's process: selects the first tab that shows it, or opens a tab for it if there is none.  Never asks to open a
	 *	process.
	 *
	 * \return Returns true if a tab shows the process.
	 **/
	bool CDeusHexMachinaWindow::ShowCurProcess() {
		if ( !m_pmhMemHack || !m_pmhMemHack->Process().ProcIsOpened() ) { return false; }
		try {
			for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
				if ( TabProcess( I ) != &m_pmhMemHack->Process() ) { continue; }
				auto ptTab = Tab();
				if ( ptTab && size_t( ptTab->GetCurSel() ) != I ) {
					ptTab->SetCurSel( int( I ) );
					TabSelChanged( ptTab, int( I ), nullptr );
				}
				SyncTabEmulation( I, true );
				return true;
			}
			return OpenCurProcess();
		}
		catch ( ... ) { return false; }
	}

	// Closes the active tab.
	void CDeusHexMachinaWindow::CloseTab() {
		const size_t sIdx = CurrentTab();
		if ( sIdx == SIZE_MAX ) { return; }
		// Modified files are offered to be saved first; cancelling keeps the tab open.
		if ( !QueryCloseTab( sIdx ) ) { return; }
		RemoveTab( sIdx );
	}

	// Close all tabs.
	void CDeusHexMachinaWindow::CloseAllTabs() {
		if ( !QueryCloseAll() ) { return; }
		while ( m_vTabs.size() ) {
			RemoveTab( m_vTabs.size() - 1 );
		}
	}

	/**
	 * Closes every tab but the current one (Close All Except This).  Modified files are offered to be saved first; cancelling
	 *	stops the closing.
	 **/
	void CDeusHexMachinaWindow::CloseOtherTabs() {
		size_t sKeep = CurrentTab();
		if ( sKeep == SIZE_MAX ) { return; }
		for ( size_t I = m_vTabs.size(); I--; ) {
			if ( I == sKeep ) { continue; }
			if ( I >= m_vTabs.size() ) { continue; }
			if ( !QueryCloseTab( I ) ) { break; }
			RemoveTab( I );
			if ( I < sKeep ) { --sKeep; }
		}
		auto ptTab = Tab();
		if ( ptTab && sKeep < m_vTabs.size() && size_t( ptTab->GetCurSel() ) != sKeep ) {
			ptTab->SetCurSel( int( sKeep ) );
			TabSelChanged( ptTab, int( sKeep ), nullptr );
		}
	}

	/**
	 * Copies the full path of the current file, or only its name, to the clipboard as text (Copy File Path, Copy File Name).
	 *
	 * \param _bNameOnly If true, only the file name (with its extension) is copied.
	 **/
	void CDeusHexMachinaWindow::CopyFilePath( bool _bNameOnly ) {
		const CHexEditorFile * phefFile = CurrentFile();
		if ( !phefFile || phefFile->IsUntitled() ) { return; }
		try {
			const std::wstring wsPath = _bNameOnly ? phefFile->Path().filename().wstring() : phefFile->Path().wstring();
			if ( wsPath.empty() ) { return; }
			lsw::LSW_CLIPBOARD cbClipBoard( Wnd(), true );
			if ( cbClipBoard.SetText( wsPath.c_str(), wsPath.size() ) ) {
				SetStatusBarText( (_bNameOnly ? _DEC_WS_DD521DCC_Copied_the_file_name_ : _DEC_WS_A4DBD29D_Copied_the_file_path_).c_str(), false );
			}
			else {
				SetStatusBarText( (_bNameOnly ? _DEC_WS_A654B7F9_Failed_to_copy_the_file_name_ : _DEC_WS_DFDD78A8_Failed_to_copy_the_file_path_).c_str(), true );
			}
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Runs a Format-menu command on the current tab (Uppercase, Lowercase, Capitalize, Duplicate, Move Lines Up, Move Lines
	 *	Down).
	 *
	 * \param _wId The command.
	 **/
	void CDeusHexMachinaWindow::FormatCommand( WORD _wId ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		try {
			HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			CSecureWString swsMsg;
			bool bOk = false;
			switch ( _wId ) {
				case Layout::MX_M_FORMAT_UPPERCASE : { bOk = phecControl->ChangeCase( CHexEditorControl::MX_CC_UPPER, swsMsg ); break; }
				case Layout::MX_M_FORMAT_LOWERCASE : { bOk = phecControl->ChangeCase( CHexEditorControl::MX_CC_LOWER, swsMsg ); break; }
				case Layout::MX_M_FORMAT_CAPITALIZE : { bOk = phecControl->ChangeCase( CHexEditorControl::MX_CC_CAPITALIZE, swsMsg ); break; }
				case Layout::MX_M_FORMAT_DUPLICATE : { bOk = phecControl->Duplicate( swsMsg ); break; }
				case Layout::MX_M_FORMAT_MOVE_LINES_UP : { bOk = phecControl->MoveLines( true, swsMsg ); break; }
				case Layout::MX_M_FORMAT_MOVE_LINES_DOWN : { bOk = phecControl->MoveLines( false, swsMsg ); break; }
				default : {
					::SetCursor( hOld );
					return;
				}
			}
			::SetCursor( hOld );
			LSW_SETREDRAW srRedraw( StatusBar() );
			SetStatusBarText( swsMsg.c_str(), !bOk );
			UpdateStatusBar_PosValue_StartSize();
			UpdateStatusBar_Size();
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	// Performs an Undo.
	void CDeusHexMachinaWindow::Undo() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->Undo( wsMsg );
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( wsMsg.c_str(), bWarning );
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_Size();
	}

	// Performs a Redo.
	void CDeusHexMachinaWindow::Redo() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->Redo( wsMsg );
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( wsMsg.c_str(), bWarning );
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_Size();
	}

	// Performs a Cut.
	void CDeusHexMachinaWindow::Cut() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->Cut( wsMsg );
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( wsMsg.c_str(), bWarning );
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_Size();
	}

	// Performs a Copy As.
	void CDeusHexMachinaWindow::Copy( MX_COPY_AS _caFormat ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->CopyAs( _caFormat, wsMsg );
		SetStatusBarText( wsMsg.c_str(), bWarning );
	}

	/**
	 * Performs a Paste from the active clipboard into the current editor.
	 **/
	void CDeusHexMachinaWindow::Paste() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->Paste( wsMsg );
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( wsMsg.c_str(), bWarning );
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_Size();
	}

	/**
	 * Makes a clipboard the active clipboard for Cut, Copy, and Paste.
	 * 
	 * \param _sIdx The clipboard index (0 is the Windows clipboard).
	 **/
	void CDeusHexMachinaWindow::SelectClipboard( size_t _sIdx ) {
		if ( !CCopyPasteManager::SetActiveClipboard( _sIdx ) ) { return; }
		UpdateStatusBar_Clipboard();
		try {
			CSecureWString swsMsg = _DEC_WS_BB6B1B5E_Active_clipboard__;
			if ( _sIdx == CCopyPasteManager::WindowsClipboard ) {
				swsMsg += _DEC_WS_C783AD2B_Windows_Clipboard;
			}
			else {
				swsMsg += _DEC_WS_BFD22120_Clipboard_;
				swsMsg += std::to_wstring( _sIdx );
			}
			SetStatusBarText( swsMsg.c_str(), false );
		}
		catch ( ... ) {}
	}

	/**
	 * Empties all clipboards (the Windows clipboard only if it holds this application's data).
	 **/
	void CDeusHexMachinaWindow::ClearClipboards() {
		CCopyPasteManager::ClearAll();
		SetStatusBarText( _DEC_WS_82513983_Cleared_all_clipboards_.c_str(), false );
	}

	// Delete the selection.
	void CDeusHexMachinaWindow::DeleteSelectedOrCaret() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->DeleteSelectedOrCaret( wsMsg );
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( wsMsg.c_str(), bWarning );
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_Size();
	}

	// Deletes the character prior to the caret (backspace).
	void CDeusHexMachinaWindow::DeletePriorToCaret() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->DeletePriorToCaret( wsMsg );
		LSW_SETREDRAW srRedraw( StatusBar() );
		SetStatusBarText( wsMsg.c_str(), bWarning );
		UpdateStatusBar_PosValue_StartSize();
		UpdateStatusBar_Size();
	}

	// Select all.
	void CDeusHexMachinaWindow::SelectAll() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->SelectAll();
	}

	// Select word.
	void CDeusHexMachinaWindow::SelectWord() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->SelectWord();
	}

	// Select line.
	void CDeusHexMachinaWindow::SelectLine() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->SelectLine();
	}

	// Reverse the selection.
	void CDeusHexMachinaWindow::ReverseSelection() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->ReverseSelection();
	}

	// Sets the caret to the beginning of the selection.
	void CDeusHexMachinaWindow::MarkSelectionStart() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->MarkSelectionStart( wsMsg );
		SetStatusBarText( wsMsg.c_str(), bWarning );
	}

	// Sets the caret to the end of the selection.
	void CDeusHexMachinaWindow::MarkSelectionEnd() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->MarkSelectionEnd( wsMsg );
		SetStatusBarText( wsMsg.c_str(), bWarning );
	}

	// Moves the selection back.
	void CDeusHexMachinaWindow::MoveSelectionBack() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->MoveSelectionBack( wsMsg );
		SetStatusBarText( wsMsg.c_str(), bWarning );
	}

	// Moves the selection forward.
	void CDeusHexMachinaWindow::MoveSelectionForward() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CSecureWString wsMsg;
		bool bWarning = !phecControl->MoveSelectionForward( wsMsg );
		SetStatusBarText( wsMsg.c_str(), bWarning );
	}

	// Toggle column mode.
	void CDeusHexMachinaWindow::ToggleColumnSelection() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->SetSelectionIsColumn( !phecControl->SelectionIsColumn() );
	}

	// Enlarge font.
	void CDeusHexMachinaWindow::EnlargeFont() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		LOGFONTW lfFont;
		phecControl->IncreaseFontSize( lfFont );

		RecalcAllBut( phecControl );
	}

	// Ensmall font.
	void CDeusHexMachinaWindow::EnsmallFont() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		LOGFONTW lfFont;
		phecControl->DecreaseFontSize( lfFont );

		RecalcAllBut( phecControl );
	}

	// Reset font.
	void CDeusHexMachinaWindow::ResetFont() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CHexEditorControl::MX_FONT_SET * fsSet = phecControl->Font();
		fsSet->i32PointSize = CHexEditorControl::DefaultPointSize();
		CHexEditorControl::ChooseDefaultFont( (*fsSet), m_wDpiY, Wnd() );
		CHexEditorControl::ComputeFontMetrics( (*fsSet), m_wDpiY, Wnd() );

		phecControl->RecalcAndInvalidate();
		RecalcAllBut( phecControl );
	}

	// Sets the font size back to normal.
	void CDeusHexMachinaWindow::ResetFontSize() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		phecControl->SetFontSize( CHexEditorControl::DefaultPointSize() );

		RecalcAllBut( phecControl );
	}

	/**
	 * Shows the Mini Map Options dialog for the current hex editor.
	 **/
	void CDeusHexMachinaWindow::ShowMiniMapOptions() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();

		CMiniMapOptionsLayout::MX_MINI_MAP_OPTIONS_PARMS mmopParms;
		mmopParms.mmOptions = phecControl->GetMiniMapOptions();
		mmopParms.phecControl = phecControl;
		if ( TRUE == CMiniMapOptionsLayout::CreateMiniMapOptionsDialog( this, mmopParms ) ) {
			phecControl->SetMiniMapOptions( mmopParms.mmOptions );
			if ( mmopParms.bHide ) {
				phecControl->SetShowMiniMap( false );
			}
		}
		::SetFocus( phecControl->Wnd() );
	}

	/**
	 * Shows the Select Range dialog and selects the range entered.
	 **/
	void CDeusHexMachinaWindow::ShowSelectRange() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();

		CSelectRangeLayout::MX_SELECT_RANGE_PARMS srpParms;
		srpParms.ui64DataSize = phecControl->Size();
		srpParms.ui64Bias = phecControl->StartingAddress();
		srpParms.bHex = phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_HEX ||
			phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_SHORT_HEX;
		srpParms.bEnd = m_bSelectRangeEnd;
		// The current selection (or the caret) is the default.
		bool bHaveSel = false;
		if ( phecControl->HasSelection() ) {
			// The whole span of the selection (a column selection is selected again as a normal one).
			try {
				std::vector<MX_SEL_RANGE> vRanges;
				uint64_t ui64Start = UINT64_MAX, ui64End = 0;
				for ( uint64_t I = 0; phecControl->GatherSelection( vRanges, 1024ULL * 1024ULL, I ) && vRanges.size(); ++I ) {
					for ( const auto &srThis : vRanges ) {
						ui64Start = std::min( ui64Start, srThis.ui64Start );
						ui64End = std::max( ui64End, srThis.ui64Start + srThis.ui64Size );
					}
				}
				if ( ui64Start < ui64End ) {
					srpParms.ui64Start = ui64Start;
					srpParms.ui64Size = ui64End - ui64Start;
					bHaveSel = true;
				}
			}
			catch ( ... ) {}
		}
		if ( !bHaveSel ) {
			srpParms.ui64Start = phecControl->GetCaretAddr();
			srpParms.ui64Size = 0;
		}
		// Shown (and entered) with the custom starting address added.
		srpParms.ui64Start += srpParms.ui64Bias;

		if ( TRUE == CSelectRangeLayout::CreateSelectRangeDialog( this, srpParms ) ) {
			m_bSelectRangeEnd = srpParms.bEnd;
			phecControl->SelectRange( srpParms.ui64Start - srpParms.ui64Bias, srpParms.ui64Size );
			UpdateStatusBar_PosValue_StartSize();
		}
	}

	/**
	 * Shows the Find dialog, which searches the current tab while it is open, or the Replace dialog, which also replaces.
	 *
	 * \param _bReplace If true, the Replace dialog is shown.
	 **/
	void CDeusHexMachinaWindow::ShowFind( bool _bReplace ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return; }
		try {
			phecControl->FlushRealTimeUndo();
			const CHexEditorInterface * pheiSource = m_vTabs[sTab].pheiInterface.get();
			// A locked range belongs to the data it was made in.
			if ( m_pheiFindLock != pheiSource ) {
				m_pheiFindLock = nullptr;
				m_fpFindParms.bLockToSelection = false;
			}
			m_ui64FindAnchor = phecControl->GetSelctStartOrCaret();

			CFindLayout::MX_FIND_DIALOG_PARMS fdpParms;
			fdpParms.pfpParms = &m_fpFindParms;
			fdpParms.pvHistory = &m_vFindHistory;
			fdpParms.bReplace = _bReplace;
			fdpParms.pswsReplace = &m_swsReplaceText;
			fdpParms.pvReplaceHistory = &m_vReplaceHistory;
			fdpParms.bHasSelection = phecControl->HasSelection() && !phecControl->SelectionIsColumn();
			fdpParms.ui64SelStart = phecControl->GetSelctStartOrCaret();
			fdpParms.ui64SelSize = fdpParms.bHasSelection ? phecControl->GetTotalSelectedBytes() : 0;
			fdpParms.fAction = [this, pheiSource]( CFindLayout::MX_FIND_ACTION _faAction, CSecureWString &_swsStatus ) {
				m_pheiFindLock = m_fpFindParms.bLockToSelection ? pheiSource : nullptr;
				bool bFound;
				if ( _faAction == CFindLayout::MX_FA_REPLACE || _faAction == CFindLayout::MX_FA_REPLACE_ALL ) {
					bFound = DoReplace( _faAction, m_fpFindParms.bUp, _swsStatus );
					SetStatusBarText( _swsStatus.c_str(), !bFound );
				}
				else {
					bFound = DoFind( m_fpFindParms, _faAction, _swsStatus );
				}
				UpdateStatusBar_PosValue_StartSize();
				return bFound;
			};
			CFindLayout::CreateFindDialog( this, fdpParms );
			m_pheiFindLock = m_fpFindParms.bLockToSelection ? pheiSource : nullptr;
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Finds the next or previous match of the last search (Find -> Find Next/Find Previous).  With Quick Find Next/Previous,
	 *	the selected bytes are searched for instead.
	 *
	 * \param _bUp Searches backward.
	 **/
	void CDeusHexMachinaWindow::FindAgain( bool _bUp ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return; }
		try {
			CHexFind::MX_FIND_PARMS fpParms = m_fpFindParms;
			const uint64_t ui64SelSize = phecControl->HasSelection() ? phecControl->GetTotalSelectedBytes() : 0;
			if ( fpParms.bQuickFind && ui64SelSize && ui64SelSize <= 1024 && !phecControl->SelectionIsColumn() ) {
				// The selected bytes are searched for (the Find dialog keeps its text).
				std::vector<uint8_t> vBytes;
				if ( m_vTabs[sTab].pheiInterface->Read( phecControl->GetSelctStartOrCaret(), vBytes, size_t( ui64SelSize ) ) && vBytes.size() ) {
					std::string sHex;
					CUtilities::BytesToHex( vBytes.data(), vBytes.size(), sHex );
					fpParms.swsQuery.clear();
					for ( char cThis : sHex ) { fpParms.swsQuery.push_back( wchar_t( cThis ) ); }
					fpParms.ftType = CHexFind::MX_FT_HEX;
					fpParms.bRegex = fpParms.bWildcards = fpParms.bTypeSpecifiers = fpParms.bLockToSelection = false;
				}
			}
			else if ( fpParms.swsQuery.empty() ) {
				ShowFind();
				return;
			}
			if ( fpParms.bLockToSelection && m_pheiFindLock != m_vTabs[sTab].pheiInterface.get() ) { fpParms.bLockToSelection = false; }

			CSecureWString swsStatus;
			const bool bFound = DoFind( fpParms, _bUp ? CFindLayout::MX_FA_PREV : CFindLayout::MX_FA_NEXT, swsStatus );
			UpdateStatusBar_PosValue_StartSize();
			SetStatusBarText( swsStatus.c_str(), !bFound );
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	CDeusHexMachinaWindow::MX_FIND_WAIT::~MX_FIND_WAIT() {
		for ( auto hWnd : vDisabled ) { ::EnableWindow( hWnd, TRUE ); }
		delete pwDialog;
		if ( bPumping && hActive && ::IsWindow( hActive ) ) { ::SetActiveWindow( hActive ); }
		if ( pwOwner ) { ::SetCursor( hOldCursor ); }
	}

	/**
	 * Starts waiting: the wait cursor is shown.
	 *
	 * \param _pwOwner The Hex Editor window.
	 **/
	void CDeusHexMachinaWindow::MX_FIND_WAIT::Begin( CWidget * _pwOwner ) {
		pwOwner = _pwOwner;
		hOwner = _pwOwner ? _pwOwner->Wnd() : NULL;
		ullStart = ullLastPump = ::GetTickCount64();
		hOldCursor = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
	}

	/**
	 * Called as the search progresses.
	 *
	 * \param _dProgress How far the search has gone (0 to 1).
	 * \return Returns false to stop the search.
	 **/
	bool CDeusHexMachinaWindow::MX_FIND_WAIT::Progress( double _dProgress ) {
		if ( ::GetAsyncKeyState( VK_ESCAPE ) & 0x8000 ) { bCancel = true; }
		if ( bCancel ) { return false; }
		const ULONGLONG ullNow = ::GetTickCount64();
		const ULONGLONG ullElapsed = ullNow - ullStart;
		if ( ullElapsed < 1000 ) { return true; }
		if ( !bPumping ) {
			bPumping = true;
			hActive = ::GetActiveWindow();
			const HWND hWnds[] = { ::GetAncestor( hOwner, GA_ROOTOWNER ), ::GetAncestor( hOwner, GA_ROOT ), ::GetActiveWindow() };
			for ( HWND hThis : hWnds ) {
				if ( hThis && ::IsWindowEnabled( hThis ) && std::find( vDisabled.begin(), vDisabled.end(), hThis ) == vDisabled.end() ) {
					::EnableWindow( hThis, FALSE );
					vDisabled.push_back( hThis );
				}
			}
		}
		if ( !pwDialog && ullElapsed >= 10000 ) {
			fppParms.pbCancel = &bCancel;
			pwDialog = CFindLayout::CreateFindProgress( pwOwner, fppParms );
		}
		if ( ullNow - ullLastPump < 50 ) { return true; }
		ullLastPump = ullNow;
		if ( pwDialog ) { static_cast<CFindProgressDialog *>(pwDialog)->SetProgress( _dProgress ); }
		MSG mMsg;
		while ( ::PeekMessageW( &mMsg, NULL, 0, 0, PM_REMOVE ) ) {
			if ( mMsg.message == WM_QUIT ) {
				::PostQuitMessage( int( mMsg.wParam ) );
				bCancel = true;
				break;
			}
			if ( pwDialog && pwDialog->Wnd() && ::IsDialogMessageW( pwDialog->Wnd(), &mMsg ) ) { continue; }
			::TranslateMessage( &mMsg );
			::DispatchMessageW( &mMsg );
		}
		return !bCancel;
	}

	/**
	 * Replaces the selected match of the last search and finds the next or previous one (Find -> Replace Next/Replace Previous).
	 *
	 * \param _bUp Searches backward.
	 **/
	void CDeusHexMachinaWindow::ReplaceAgain( bool _bUp ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return; }
		if ( m_fpFindParms.swsQuery.empty() ) {
			ShowFind( true );
			return;
		}
		CSecureWString swsStatus;
		const bool bDone = DoReplace( CFindLayout::MX_FA_REPLACE, _bUp, swsStatus );
		UpdateStatusBar_PosValue_StartSize();
		SetStatusBarText( swsStatus.c_str(), !bDone );
	}

	/**
	 * Replaces in the current tab with the last search and replacement.  Replace replaces the selection if it is a match and
	 *	selects the next match; Replace All replaces every match.
	 *
	 * \param _faAction MX_FA_REPLACE or MX_FA_REPLACE_ALL.
	 * \param _bUp Replace searches backward.
	 * \param _swsStatus Receives a description of the result.
	 * \return Returns true if something was replaced or a match was selected.
	 **/
	bool CDeusHexMachinaWindow::DoReplace( CFindLayout::MX_FIND_ACTION _faAction, bool _bUp, CSecureWString &_swsStatus ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return false; }
		try {
			std::shared_ptr<CHexEditorInterface> spSource = m_vTabs[sTab].pheiInterface;
			phecControl->FlushRealTimeUndo();
			if ( spSource->ReadOnly() ) {
				_swsStatus = _DEC_WS_D4FFE2E0_File_is_Read_Only;
				return false;
			}

			CHexFind::MX_FIND_PARMS fpParms = m_fpFindParms;
			fpParms.csCharSet = phecControl->GetCharacterSet();
			fpParms.bBigEndian = phecControl->IsBigEndian();
			fpParms.bUp = _bUp;
			CHexFind hfFind;
			if ( !hfFind.Compile( fpParms, _swsStatus ) ) { return false; }
			std::vector<uint8_t> vReplacement;
			if ( !CHexFind::EncodeReplacement( fpParms, hfFind.Type(), m_swsReplaceText, vReplacement, _swsStatus ) ) { return false; }

			const uint64_t ui64Size = spSource->Size();
			const bool bLocked = fpParms.bLockToSelection && m_pheiFindLock == spSource.get();
			uint64_t ui64Start = 0, ui64End = ui64Size;
			if ( bLocked ) {
				ui64Start = std::min( fpParms.ui64LockStart, ui64Size );
				ui64End = std::min( ui64Size - ui64Start, fpParms.ui64LockSize ) + ui64Start;
			}
			SetFindReadableRanges( (*spSource), hfFind, ui64Start, ui64End );
			CHexEditorInterface * pheiSource = spSource.get();
			CHexFind::CReader rReader = [pheiSource]( uint64_t _ui64Addr, size_t _sSize, std::vector<uint8_t> &_vDst ) {
				return pheiSource->Read( _ui64Addr, _vDst, _sSize );
			};
			auto fControl = [&]() -> CHexEditorControl * {
				for ( const auto & htTab : m_vTabs ) {
					if ( htTab.pheiInterface == spSource ) { return htTab.phecWidget; }
				}
				return nullptr;
			};
			auto fAdjustLock = [&]( const std::vector<CHexFind::MX_FIND_MATCH> &_vReplaced ) {
				if ( !bLocked ) { return; }
				int64_t i64Size = int64_t( m_fpFindParms.ui64LockSize );
				for ( const auto & fmThis : _vReplaced ) { i64Size += int64_t( vReplacement.size() ) - int64_t( fmThis.ui64Size ); }
				m_fpFindParms.ui64LockSize = uint64_t( std::max<int64_t>( i64Size, 0 ) );
			};

			if ( _faAction == CFindLayout::MX_FA_REPLACE_ALL ) {
				MX_FIND_WAIT fwWait;
				fwWait.Begin( this );
				CHexFind::CProgress pProgress = [&fwWait]( double _dProgress ) { return fwWait.Progress( _dProgress ); };
				std::vector<CHexFind::MX_FIND_MATCH> vMatches;
				bool bTooMany = false;
				if ( (!hfFind.FindAll( rReader, ui64Start, ui64End, fpParms.bLimit ? fpParms.ui64Limit : 0, vMatches, bTooMany, pProgress ) && !bTooMany) ||
					fwWait.bCancel ) {
					_swsStatus = _DEC_WS_CE5EEB4C_The_search_was_stopped_;
					return false;
				}
				phecControl = fControl();
				if ( !phecControl ) { return false; }
				if ( vMatches.empty() ) {
					_swsStatus = _DEC_WS_01A4AED5_Not_found_;
					return false;
				}
				uint64_t ui64Replaced = 0;
				CHexFind::CProgress pEscape = []( double ) { return (::GetAsyncKeyState( VK_ESCAPE ) & 0x8000) == 0; };
				const bool bOk = phecControl->ReplaceMatches( vMatches, vReplacement, ui64Replaced, pEscape, _swsStatus );
				if ( ui64Replaced ) {
					fAdjustLock( std::vector<CHexFind::MX_FIND_MATCH>( vMatches.end() - ptrdiff_t( ui64Replaced ), vMatches.end() ) );
				}
				if ( !bOk ) { return ui64Replaced != 0; }
				_swsStatus = std::to_wstring( ui64Replaced );
				_swsStatus += (ui64Replaced == 1) ? _DEC_WS_2025F0B9__occurrence_replaced_ : _DEC_WS_5411155D__occurrences_replaced_;
				if ( bTooMany ) { _swsStatus += _DEC_WS_817D7866___The_limit_was_reached__so_there_may_be_more_; }
				return true;
			}

			bool bReplaced = false;
			if ( phecControl->HasSelection() && !phecControl->SelectionIsColumn() ) {
				const uint64_t ui64SelStart = phecControl->GetSelctStartOrCaret();
				const uint64_t ui64SelSize = phecControl->GetTotalSelectedBytes();
				if ( ui64SelStart >= ui64Start && ui64SelStart <= ui64End && ui64SelSize <= ui64End - ui64SelStart ) {
					CHexFind::MX_FIND_MATCH fmMatch;
					bool bWrapped = false;
					if ( hfFind.FindNext( rReader, ui64Start, ui64SelStart + ui64SelSize, ui64SelStart, false, false, fmMatch, CHexFind::CProgress(), bWrapped ) &&
						fmMatch.ui64Addr == ui64SelStart && fmMatch.ui64Size == ui64SelSize ) {
						const std::vector<CHexFind::MX_FIND_MATCH> vOne = { fmMatch };
						uint64_t ui64Replaced = 0;
						if ( !phecControl->ReplaceMatches( vOne, vReplacement, ui64Replaced, CHexFind::CProgress(), _swsStatus ) ) { return false; }
						bReplaced = ui64Replaced != 0;
						if ( bReplaced ) {
							fAdjustLock( vOne );
							if ( _bUp ) { phecControl->SetCaretAddr( ui64SelStart ); }
						}
					}
				}
			}

			CSecureWString swsFind;
			CHexFind::MX_FIND_PARMS fpFind = m_fpFindParms;
			fpFind.bUp = _bUp;
			const bool bFound = DoFind( fpFind, _bUp ? CFindLayout::MX_FA_PREV : CFindLayout::MX_FA_NEXT, swsFind );
			if ( !bReplaced ) {
				_swsStatus = swsFind;
				return bFound;
			}
			_swsStatus = _DEC_WS_A212B7A0_Replaced_1_occurrence_;
			if ( !bFound ) { _swsStatus += _DEC_WS_631775BE___No_more_were_found_; }
			return true;
		}
		catch ( ... ) {
			_swsStatus = _DEC_WS_F39F91A5_Out_of_memory_;
			return false;
		}
	}

	/**
	 * Shows the Find Strings dialog and finds the strings in the current tab (Find -> Find Strings...).  The strings are shown in
	 *	the Find Results.
	 **/
	void CDeusHexMachinaWindow::ShowFindStrings() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();
		CFindStringsLayout::MX_FIND_STRINGS_PARMS fspParms;
		fspParms.ppParms = &m_fspStringsParms;
		fspParms.bHasSelection = phecControl->HasSelection() && !phecControl->SelectionIsColumn();
		if ( !CFindStringsLayout::CreateFindStringsDialog( this, fspParms ) ) { return; }
		CSecureWString swsStatus;
		const bool bDone = DoFindStrings( swsStatus );
		UpdateStatusBar_PosValue_StartSize();
		SetStatusBarText( swsStatus.c_str(), !bDone );
	}

	/**
	 * Finds strings in the current tab with the settings in m_fspStringsParms and stores them in the Find Results.
	 *
	 * \param _swsStatus Receives a description of the result.
	 * \return Returns true if the search was done (even if nothing was found).
	 **/
	bool CDeusHexMachinaWindow::DoFindStrings( CSecureWString &_swsStatus ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return false; }
		try {
			std::shared_ptr<CHexEditorInterface> spSource = m_vTabs[sTab].pheiInterface;
			CFindStrings fsFind;
			if ( !fsFind.Prepare( m_fspStringsParms, _swsStatus ) ) { return false; }

			const uint64_t ui64Size = spSource->Size();
			uint64_t ui64Start = 0, ui64End = ui64Size;
			if ( m_fspStringsParms.bSelection && phecControl->HasSelection() && !phecControl->SelectionIsColumn() ) {
				ui64Start = std::min( phecControl->GetSelctStartOrCaret(), ui64Size );
				ui64End = std::min( ui64Size - ui64Start, phecControl->GetTotalSelectedBytes() ) + ui64Start;
			}

			std::vector<CFindStrings::MX_ENCODING> vEncodings;
			const CFindStrings::MX_ENCODING eUtf16 = phecControl->IsBigEndian() ? CFindStrings::MX_E_UTF16BE : CFindStrings::MX_E_UTF16LE;
			switch ( m_fspStringsParms.stType ) {
				case CFindStrings::MX_ST_UTF8 : { vEncodings.push_back( CFindStrings::MX_E_UTF8 ); break; }
				case CFindStrings::MX_ST_UNICODE : { vEncodings.push_back( eUtf16 ); break; }
				case CFindStrings::MX_ST_ASCII_UNICODE : {
					vEncodings.push_back( CFindStrings::MX_E_ANSI );
					vEncodings.push_back( eUtf16 );
					break;
				}
				default : { vEncodings.push_back( CFindStrings::MX_E_ANSI ); }
			}

			CHexEditorInterface * pheiSource = spSource.get();
			CHexFind::CReader rReader = [pheiSource]( uint64_t _ui64Addr, size_t _sSize, std::vector<uint8_t> &_vDst ) {
				return pheiSource->Read( _ui64Addr, _vDst, _sSize );
			};
			std::vector<std::pair<uint64_t, uint64_t>> vPieces;
			if ( !spSource->ReadableRanges( ui64Start, ui64End, vPieces ) ) {
				vPieces.clear();
				if ( ui64End > ui64Start ) { vPieces.push_back( { ui64Start, ui64End } ); }
			}
			uint64_t ui64Total = 0;
			for ( const auto & pThis : vPieces ) { ui64Total += pThis.second - pThis.first; }

			MX_FIND_WAIT fwWait;
			fwWait.Begin( this );

			std::vector<CFindResults::MX_FIND_SET> vSets;
			bool bTooMany = false;
			bool bStopped = false;
			uint64_t ui64Found = 0;
			const uint64_t ui64Limit = m_fpFindParms.bLimit ? m_fpFindParms.ui64Limit : 0;
			for ( size_t I = 0; I < vEncodings.size() && !bStopped; ++I ) {
				const double dBase = double( I ) / double( vEncodings.size() );
				const double dScale = 1.0 / double( vEncodings.size() );
				CFindResults::MX_FIND_SET fsSet;
				bool bSetTooMany = false;
				uint64_t ui64Done = 0;
				for ( const auto & pThis : vPieces ) {
					const uint64_t ui64Len = pThis.second - pThis.first;
					const double dPieceBase = dBase + dScale * (ui64Total ? double( ui64Done ) / double( ui64Total ) : 0.0);
					const double dPieceScale = dScale * (ui64Total ? double( ui64Len ) / double( ui64Total ) : 0.0);
					CHexFind::CProgress pProgress = [&fwWait, dPieceBase, dPieceScale]( double _dProgress ) { return fwWait.Progress( dPieceBase + _dProgress * dPieceScale ); };
					const uint64_t ui64Left = ui64Limit ? (ui64Limit - std::min<uint64_t>( ui64Limit, ui64Found + fsSet.vMatches.size() )) : 0;
					std::vector<CHexFind::MX_FIND_MATCH> vPiece;
					bool bPieceTooMany = false;
					const bool bOk = fsFind.Find( vEncodings[I], rReader, pThis.first, pThis.second, ui64Left, vPiece, bPieceTooMany, pProgress );
					fsSet.vMatches.insert( fsSet.vMatches.end(), vPiece.begin(), vPiece.end() );
					if ( bPieceTooMany ) {
						bSetTooMany = true;
						break;
					}
					if ( !bOk || fwWait.bCancel ) {
						bStopped = true;
						break;
					}
					ui64Done += ui64Len;
				}
				if ( bStopped && fsSet.vMatches.empty() ) { break; }
				ui64Found += fsSet.vMatches.size();
				const bool bWide = vEncodings[I] == CFindStrings::MX_E_UTF16LE || vEncodings[I] == CFindStrings::MX_E_UTF16BE;
				fsSet.swsQuery = CFindStrings::TypeName( bWide ? CFindStrings::MX_ST_UNICODE :
					(vEncodings[I] == CFindStrings::MX_E_UTF8 ? CFindStrings::MX_ST_UTF8 : CFindStrings::MX_ST_ASCII) );
				fsSet.ftType = bWide ? CHexFind::MX_FT_UNICODE : CHexFind::MX_FT_ASCII;
				fsSet.bStrings = true;
				fsSet.ui32StringEncoding = uint32_t( vEncodings[I] );
				fsSet.wpSource = spSource;
				fsSet.swsSourceName = spSource->TabString();
				fsSet.ui64RangeStart = ui64Start;
				fsSet.ui64RangeEnd = ui64End;
				fsSet.bTooMany = bSetTooMany;
				vSets.push_back( std::move( fsSet ) );
				if ( bSetTooMany ) {
					bTooMany = true;
					break;
				}
			}

			if ( bStopped && !ui64Found ) {
				_swsStatus = _DEC_WS_CE5EEB4C_The_search_was_stopped_;
				return false;
			}
			bool bFirst = true;
			bool bHaveFirst = false;
			CHexFind::MX_FIND_MATCH fmFirst;
			for ( auto & fsThis : vSets ) {
				if ( fsThis.vMatches.size() && (!bHaveFirst || fsThis.vMatches[0].ui64Addr < fmFirst.ui64Addr) ) {
					fmFirst = fsThis.vMatches[0];
					bHaveFirst = true;
				}
				m_frFindResults.Add( std::move( fsThis ), bFirst ? m_fpFindParms.bMultipleRanges : true );
				bFirst = false;
			}
			RefreshFindColors();
			ShowFindResults();

			if ( bStopped ) {
				_swsStatus = _DEC_WS_CE5EEB4C_The_search_was_stopped_;
				if ( ui64Found == 1 ) { _swsStatus += _DEC_WS_056AEC2C__1_string_was_found_before_it_stopped_; }
				else {
					_swsStatus += L' ';
					_swsStatus += std::to_wstring( ui64Found );
					_swsStatus += _DEC_WS_626F37C1__strings_were_found_before_it_stopped_;
				}
			}
			else {
				_swsStatus = std::to_wstring( ui64Found );
				_swsStatus += (ui64Found == 1) ? _DEC_WS_3003BC6D__string_found_ : _DEC_WS_4CD36451__strings_found_;
				if ( bTooMany ) { _swsStatus += _DEC_WS_817D7866___The_limit_was_reached__so_there_may_be_more_; }
			}
			for ( const auto & htTab : m_vTabs ) {
				if ( htTab.pheiInterface == spSource && htTab.phecWidget && bHaveFirst ) {
					htTab.phecWidget->SelectRange( fmFirst.ui64Addr, fmFirst.ui64Size );
				}
			}
			return true;
		}
		catch ( ... ) {
			_swsStatus = _DEC_WS_F39F91A5_Out_of_memory_;
			return false;
		}
	}

	/**
	 * Repeats the last Go To (Find -> Goto Again).  A relative Go To ("+100" or "-100") moves by the same amount again.
	 **/
	void CDeusHexMachinaWindow::GoToAgain() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		if ( !m_bHaveGoTo ) {
			ShowGoTo();
			return;
		}
		const uint64_t ui64Size = phecControl->Size();
		const uint64_t ui64Bias = phecControl->StartingAddress();
		uint64_t ui64Target;
		if ( m_bGoToRelative ) {
			const uint64_t ui64Caret = phecControl->GetCaretAddr();
			const uint64_t ui64Dist = (m_i64GoToDelta < 0) ? (uint64_t( 0 ) - uint64_t( m_i64GoToDelta )) : uint64_t( m_i64GoToDelta );
			if ( m_i64GoToDelta < 0 ? (ui64Dist > ui64Caret) : (ui64Dist > ui64Size - std::min( ui64Caret, ui64Size )) ) {
				SetStatusBarText( _DEC_WS_D08434A5_Address_out_of_range_.c_str(), true );
				return;
			}
			ui64Target = (m_i64GoToDelta < 0) ? (ui64Caret - ui64Dist) : (ui64Caret + ui64Dist);
		}
		else {
			if ( m_ui64GoToShown < ui64Bias || m_ui64GoToShown - ui64Bias > ui64Size ) {
				SetStatusBarText( _DEC_WS_D08434A5_Address_out_of_range_.c_str(), true );
				return;
			}
			ui64Target = m_ui64GoToShown - ui64Bias;
		}
		phecControl->SetCaretAddr( ui64Target );
		phecControl->EnsureVisible( ui64Target );
		UpdateStatusBar_PosValue_StartSize();
	}

	/**
	 * Moves the caret to the previous or next sector (multiple of 0x200 bytes, counting the starting address) (Find -> Previous
	 *	Sector/Next Sector).
	 *
	 * \param _bPrev Moves to the previous sector.
	 **/
	void CDeusHexMachinaWindow::GoToSector( bool _bPrev ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		constexpr uint64_t ui64Sector = 0x200;
		const uint64_t ui64Size = phecControl->Size();
		const uint64_t ui64Bias = phecControl->StartingAddress();
		const uint64_t ui64Caret = std::min( phecControl->GetCaretAddr(), ui64Size );
		const uint64_t ui64Shown = ui64Caret + ui64Bias;
		uint64_t ui64Target;
		if ( _bPrev ) {
			const uint64_t ui64Into = ui64Shown % ui64Sector;
			ui64Target = ui64Into ? (ui64Shown - ui64Into) : (ui64Shown >= ui64Sector ? ui64Shown - ui64Sector : 0);
		}
		else {
			const uint64_t ui64Base = ui64Shown - (ui64Shown % ui64Sector);
			ui64Target = (UINT64_MAX - ui64Base < ui64Sector) ? UINT64_MAX : (ui64Base + ui64Sector);
		}
		ui64Target = std::clamp( ui64Target, ui64Bias, ui64Bias + ui64Size ) - ui64Bias;
		phecControl->SetCaretAddr( ui64Target );
		phecControl->EnsureVisible( ui64Target );
		UpdateStatusBar_PosValue_StartSize();
	}

	/**
	 * Shows the Add/Edit Bookmark dialog (Find -> Add/Edit Bookmark...).  A bookmark at the caret is edited; otherwise a bookmark
	 *	is added at the selection or caret.
	 **/
	void CDeusHexMachinaWindow::ShowAddBookmark( size_t _sEdit ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return; }
		if ( _sEdit != SIZE_MAX && _sEdit >= m_vTabs[sTab].vBookmarks.size() ) { return; }
		try {
			std::shared_ptr<CHexEditorInterface> spSource = m_vTabs[sTab].pheiInterface;
			const uint64_t ui64Caret = phecControl->GetCaretAddr();
			CBookmarkLayout::MX_BOOKMARK_PARMS bpParms;
			bpParms.ui64Bias = phecControl->StartingAddress();
			bpParms.ui64DataSize = spSource->Size();
			uint64_t ui64At = ui64Caret;
			const size_t sIdx = (_sEdit != SIZE_MAX) ? _sEdit : BookmarkAtCaret( sTab, ui64At );
			if ( sIdx != SIZE_MAX ) {
				bpParms.bBookmark = m_vTabs[sTab].vBookmarks[sIdx];
				bpParms.bEditing = true;
			}
			else {
				bpParms.bBookmark.ui32Type = CUtilities::MX_DT_UINT8;
				bpParms.bBookmark.ui64Start = ui64Caret;
				if ( phecControl->HasSelection() && !phecControl->SelectionIsColumn() ) {
					const uint64_t ui64Sel = phecControl->GetTotalSelectedBytes();
					bpParms.bBookmark.ui64Start = phecControl->GetSelctStartOrCaret();
					if ( ui64Sel > 1 && ui64Sel <= 0x7FFFFFFFULL ) { bpParms.bBookmark.ui32ArraySize = uint32_t( ui64Sel ); }
				}
				bpParms.bBookmark.ui64Size = CBookmarks::SizeOf( bpParms.bBookmark.ui32Type, bpParms.bBookmark.ui32ArraySize );
			}
			if ( !CBookmarkLayout::CreateBookmarkDialog( this, bpParms ) ) { return; }

			const size_t sNowTab = TabOf( spSource.get() );
			if ( sNowTab == SIZE_MAX ) { return; }
			std::vector<CBookmarks::MX_BOOKMARK> & vBookmarks = m_vTabs[sNowTab].vBookmarks;
			if ( bpParms.bEditing && sIdx < vBookmarks.size() ) {
				vBookmarks[sIdx] = bpParms.bBookmark;
				SetStatusBarText( _DEC_WS_9D1411DA_Bookmark_updated_.c_str() );
			}
			else {
				if ( vBookmarks.size() >= CUiState::MX_MAX_BOOKMARKS ) {
					SetStatusBarText( _DEC_WS_C4BBACC4_There_are_too_many_bookmarks_.c_str(), true );
					return;
				}
				vBookmarks.push_back( bpParms.bBookmark );
				SetStatusBarText( _DEC_WS_AEAD286B_Bookmark_added_.c_str() );
			}
			BookmarksChanged( sNowTab );
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Finds the bookmark under the caret of a tab.  The start of the selection is checked first, then the caret (which can be just
	 *	past a selection).
	 *
	 * \param _sTab The tab (the current tab).
	 * \param _ui64Address Receives the address at which the bookmark was found.
	 * \return Returns the index of the bookmark, or SIZE_MAX.
	 **/
	size_t CDeusHexMachinaWindow::BookmarkAtCaret( size_t _sTab, uint64_t &_ui64Address ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl || _sTab >= m_vTabs.size() ) { return SIZE_MAX; }
		const std::vector<CBookmarks::MX_BOOKMARK> & vBookmarks = m_vTabs[_sTab].vBookmarks;
		if ( phecControl->HasSelection() && !phecControl->SelectionIsColumn() ) {
			const uint64_t ui64Start = phecControl->GetSelctStartOrCaret();
			const size_t sIdx = CBookmarks::FindAt( vBookmarks, ui64Start );
			if ( sIdx != SIZE_MAX ) {
				_ui64Address = ui64Start;
				return sIdx;
			}
		}
		_ui64Address = phecControl->GetCaretAddr();
		return CBookmarks::FindAt( vBookmarks, _ui64Address );
	}

	/**
	 * Removes the bookmarks at the caret or adds one at the selection or caret (Find -> Toggle Bookmark).
	 **/
	void CDeusHexMachinaWindow::ToggleBookmark() {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return; }
		try {
			std::vector<CBookmarks::MX_BOOKMARK> & vBookmarks = m_vTabs[sTab].vBookmarks;
			const uint64_t ui64Caret = phecControl->GetCaretAddr();
			uint64_t ui64At = ui64Caret;
			const size_t sIdx = BookmarkAtCaret( sTab, ui64At );
			if ( sIdx != SIZE_MAX ) {
				for ( size_t I = vBookmarks.size(); I--; ) {
					const CBookmarks::MX_BOOKMARK & bThis = vBookmarks[I];
					if ( ui64At >= bThis.ui64Start && ui64At - bThis.ui64Start < std::max<uint64_t>( bThis.ui64Size, 1 ) ) {
						vBookmarks.erase( vBookmarks.begin() + I );
					}
				}
				SetStatusBarText( _DEC_WS_90018C88_Bookmark_removed_.c_str() );
			}
			else {
				if ( vBookmarks.size() >= CUiState::MX_MAX_BOOKMARKS ) {
					SetStatusBarText( _DEC_WS_C4BBACC4_There_are_too_many_bookmarks_.c_str(), true );
					return;
				}
				CBookmarks::MX_BOOKMARK bNew;
				bNew.ui32Type = CUtilities::MX_DT_UINT8;
				bNew.ui64Start = ui64Caret;
				if ( phecControl->HasSelection() && !phecControl->SelectionIsColumn() ) {
					const uint64_t ui64Sel = phecControl->GetTotalSelectedBytes();
					bNew.ui64Start = phecControl->GetSelctStartOrCaret();
					if ( ui64Sel > 1 && ui64Sel <= 0x7FFFFFFFULL ) { bNew.ui32ArraySize = uint32_t( ui64Sel ); }
				}
				bNew.ui64Size = CBookmarks::SizeOf( bNew.ui32Type, bNew.ui32ArraySize );
				vBookmarks.push_back( std::move( bNew ) );
				SetStatusBarText( _DEC_WS_AEAD286B_Bookmark_added_.c_str() );
			}
			BookmarksChanged( sTab );
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Selects the next or previous bookmark of the current tab, wrapping around (Find -> Next Bookmark/Previous Bookmark).
	 *
	 * \param _bPrev Selects the previous bookmark.
	 **/
	void CDeusHexMachinaWindow::GoToBookmark( bool _bPrev ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return; }
		const std::vector<CBookmarks::MX_BOOKMARK> & vBookmarks = m_vTabs[sTab].vBookmarks;
		if ( vBookmarks.empty() ) {
			SetStatusBarText( _DEC_WS_CD7DDA03_There_are_no_bookmarks_.c_str(), true );
			return;
		}
		const uint64_t ui64Caret = phecControl->GetCaretAddr();
		size_t sBest = SIZE_MAX, sWrap = SIZE_MAX;
		for ( size_t I = 0; I < vBookmarks.size(); ++I ) {
			const uint64_t ui64Start = vBookmarks[I].ui64Start;
			if ( _bPrev ) {
				if ( ui64Start < ui64Caret && (sBest == SIZE_MAX || ui64Start > vBookmarks[sBest].ui64Start) ) { sBest = I; }
				if ( sWrap == SIZE_MAX || ui64Start > vBookmarks[sWrap].ui64Start ) { sWrap = I; }
			}
			else {
				if ( ui64Start > ui64Caret && (sBest == SIZE_MAX || ui64Start < vBookmarks[sBest].ui64Start) ) { sBest = I; }
				if ( sWrap == SIZE_MAX || ui64Start < vBookmarks[sWrap].ui64Start ) { sWrap = I; }
			}
		}
		if ( sBest == SIZE_MAX ) { sBest = sWrap; }
		SelectBookmark( sTab, sBest );
	}

	/**
	 * Selects a bookmark in the hex editor and shows its value in the status bar.
	 *
	 * \param _sTab The tab.
	 * \param _sIdx The index of the bookmark.
	 **/
	void CDeusHexMachinaWindow::SelectBookmark( size_t _sTab, size_t _sIdx ) {
		if ( _sTab >= m_vTabs.size() || _sTab != CurrentTab() || !m_vTabs[_sTab].pheiInterface || _sIdx >= m_vTabs[_sTab].vBookmarks.size() ) { return; }
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		try {
			const CBookmarks::MX_BOOKMARK bMark = m_vTabs[_sTab].vBookmarks[_sIdx];
			const uint64_t ui64Size = phecControl->Size();
			const uint64_t ui64Start = std::min( bMark.ui64Start, ui64Size );
			const uint64_t ui64Len = std::min( bMark.ui64Size, ui64Size - ui64Start );
			phecControl->SelectRange( ui64Start, ui64Len );
			UpdateStatusBar_PosValue_StartSize();

			CSecureWString swsStatus = bMark.swsName.empty() ? _DEC_WS_AA654656__bookmark_ : bMark.swsName;
			swsStatus.push_back( L':' );
			swsStatus.push_back( L' ' );
			CHexEditorInterface::CBuffer bData;
			const size_t sRead = size_t( std::min<uint64_t>( ui64Len, 64 ) );
			if ( !sRead || !m_vTabs[_sTab].pheiInterface->Read( ui64Start, bData, sRead ) ) { bData.clear(); }
			swsStatus += CBookmarks::TypeText( bMark );
			const CSecureWString swsValue = CBookmarks::ValueText( bMark, bData );
			if ( !swsValue.empty() ) {
				swsStatus.push_back( L' ' );
				swsStatus.push_back( L'=' );
				swsStatus.push_back( L' ' );
				swsStatus += swsValue;
			}
			SetStatusBarText( swsStatus.c_str() );
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the Bookmarks window (Tools -> Bookmarks), creating it if needed.  A new one is docked on the right, in a tab next to
	 *	the Inspector if the Inspector is docked.  If it is docked behind other dockables, its tab is selected.
	 **/
	void CDeusHexMachinaWindow::ShowBookmarks() {
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( !pmsSplitter ) { return; }
		if ( !m_pbwBookmarks ) {
			m_pbwBookmarks = static_cast<CBookmarksWindow *>(CBookmarksLayout::CreateBookmarksWindow( pmsSplitter ));
			if ( !m_pbwBookmarks ) { return; }
			m_pbwBookmarks->AddDockTarget( pmsSplitter );
			m_pbwBookmarks->SetHost( this );
			DWORD dwInspector = 0;
			if ( !m_piInspector || !pmsSplitter->CellIdOf( m_piInspector, dwInspector ) ||
				!m_pbwBookmarks->DockTo( pmsSplitter, CDockTarget::LSW_AT_TAB, dwInspector ) ) {
				m_pbwBookmarks->DockTo( pmsSplitter, CDockTarget::LSW_AT_RIGHT, pmsSplitter->RootId() );
			}
			pmsSplitter->SelectDocked( m_pbwBookmarks );
		}
		else {
			pmsSplitter->SelectDocked( m_pbwBookmarks );
			m_pbwBookmarks->SetVisible( TRUE );
		}
		m_pbwBookmarks->Refresh( false );
	}

	/**
	 * Gets the bookmarks of the current tab.
	 *
	 * \param _pheiSource Receives the data of the current tab (nullptr if no tab is open).
	 * \param _ui64Revision Receives a number that changes whenever any bookmarks change.
	 * \return Returns the bookmarks, or nullptr if no tab is open.
	 **/
	const std::vector<CBookmarks::MX_BOOKMARK> * CDeusHexMachinaWindow::BookmarksList( const CHexEditorInterface * &_pheiSource, uint64_t &_ui64Revision ) {
		_ui64Revision = m_ui64BookmarksRevision;
		_pheiSource = nullptr;
		const size_t sTab = CurrentTab();
		if ( sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return nullptr; }
		_pheiSource = m_vTabs[sTab].pheiInterface.get();
		return &m_vTabs[sTab].vBookmarks;
	}

	/**
	 * Reads the bytes of a bookmark of the current tab (at most enough for the values shown).
	 *
	 * \param _sIdx The index of the bookmark.
	 * \param _vData Receives the bytes.
	 * \return Returns true if any bytes were read.
	 **/
	bool CDeusHexMachinaWindow::BookmarksRead( size_t _sIdx, std::vector<uint8_t> &_vData ) {
		_vData.clear();
		const size_t sTab = CurrentTab();
		if ( sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface || _sIdx >= m_vTabs[sTab].vBookmarks.size() ) { return false; }
		try {
			const CBookmarks::MX_BOOKMARK & bMark = m_vTabs[sTab].vBookmarks[_sIdx];
			const uint64_t ui64Size = m_vTabs[sTab].pheiInterface->Size();
			if ( bMark.ui64Start >= ui64Size ) { return false; }
			const size_t sRead = size_t( std::min<uint64_t>( std::min<uint64_t>( bMark.ui64Size, 64 ), ui64Size - bMark.ui64Start ) );
			if ( !sRead || !m_vTabs[sTab].pheiInterface->Read( bMark.ui64Start, _vData, sRead ) ) {
				_vData.clear();
				return false;
			}
			if ( _vData.size() > sRead ) { _vData.resize( sRead ); }
			return !_vData.empty();
		}
		catch ( ... ) {
			_vData.clear();
			return false;
		}
	}

	/**
	 * Gets the starting address of the current view (the number added to the addresses shown).
	 *
	 * \return Returns the starting address.
	 **/
	uint64_t CDeusHexMachinaWindow::BookmarksStartingAddress() {
		auto phecControl = CurrentEditor();
		return phecControl ? phecControl->StartingAddress() : 0;
	}

	/**
	 * Removes bookmarks of the current tab.
	 *
	 * \param _vIdx The indices of the bookmarks.
	 **/
	void CDeusHexMachinaWindow::BookmarksDelete( const std::vector<size_t> &_vIdx ) {
		const size_t sTab = CurrentTab();
		if ( sTab >= m_vTabs.size() || _vIdx.empty() ) { return; }
		try {
			std::vector<size_t> vSorted = _vIdx;
			std::sort( vSorted.begin(), vSorted.end() );
			vSorted.erase( std::unique( vSorted.begin(), vSorted.end() ), vSorted.end() );
			std::vector<CBookmarks::MX_BOOKMARK> & vBookmarks = m_vTabs[sTab].vBookmarks;
			for ( size_t I = vSorted.size(); I--; ) {
				if ( vSorted[I] < vBookmarks.size() ) { vBookmarks.erase( vBookmarks.begin() + vSorted[I] ); }
			}
			BookmarksChanged( sTab );
			SetStatusBarText( _DEC_WS_90018C88_Bookmark_removed_.c_str() );
		}
		catch ( ... ) {}
	}

	/**
	 * Removes every bookmark of the current tab (Find -> Clear All Bookmarks).
	 **/
	void CDeusHexMachinaWindow::ClearBookmarks() {
		const size_t sTab = CurrentTab();
		if ( sTab >= m_vTabs.size() || m_vTabs[sTab].vBookmarks.empty() ) { return; }
		m_vTabs[sTab].vBookmarks.clear();
		BookmarksChanged( sTab );
		SetStatusBarText( _DEC_WS_FAAE4063_All_bookmarks_were_removed_.c_str() );
	}

	/**
	 * Updates the colors and the saved copy of the bookmarks of a tab after they change, and redraws the tab.
	 *
	 * \param _sTab The tab.
	 **/
	void CDeusHexMachinaWindow::BookmarksChanged( size_t _sTab ) {
		++m_ui64BookmarksRevision;
		if ( _sTab >= m_vTabs.size() ) { return; }
		RefreshBookmarkColors( _sTab );
		const std::wstring wsPath = BookmarkPath( _sTab );
		if ( m_pmhMemHack && !wsPath.empty() ) { m_pmhMemHack->UiState().SetFileBookmarks( wsPath, m_vTabs[_sTab].vBookmarks ); }
		if ( m_vTabs[_sTab].phecWidget && m_vTabs[_sTab].phecWidget->Wnd() ) { ::InvalidateRect( m_vTabs[_sTab].phecWidget->Wnd(), nullptr, FALSE ); }
	}

	/**
	 * Moves the bookmarks of the current tab that follow the caret to the caret.
	 **/
	void CDeusHexMachinaWindow::MoveCursorBookmarks() {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() ) { return; }
		bool bMoved = false;
		const uint64_t ui64Caret = phecControl->GetCaretAddr();
		const uint64_t ui64Size = phecControl->Size();
		for ( auto & bThis : m_vTabs[sTab].vBookmarks ) {
			if ( bThis.bMoveWithCursor && bThis.ui64Start != ui64Caret && ui64Caret < ui64Size ) {
				bThis.ui64Start = ui64Caret;
				bMoved = true;
			}
		}
		if ( bMoved ) { BookmarksChanged( sTab ); }
	}

	/**
	 * Gives the bookmarks of a tab their colors.
	 *
	 * \param _sTab The tab.
	 **/
	void CDeusHexMachinaWindow::RefreshBookmarkColors( size_t _sTab ) {
		if ( _sTab >= m_vTabs.size() || !m_vTabs[_sTab].spColors ) { return; }
		try {
			std::vector<CAddressColors::MX_RANGE> vRanges;
			vRanges.reserve( m_vTabs[_sTab].vBookmarks.size() );
			for ( const auto & bThis : m_vTabs[_sTab].vBookmarks ) {
				CAddressColors::MX_RANGE rRange;
				rRange.ui64Start = bThis.ui64Start;
				rRange.ui64Size = std::max<uint64_t>( bThis.ui64Size, 1 );
				rRange.bFore = rRange.bBack = true;
				if ( bThis.bCustomColor ) {
					rRange.crFore = MX_GetRgbValue( bThis.crFore ) | 0xFF000000;
					rRange.crBack = MX_GetRgbValue( bThis.crBack ) | 0xFF000000;
				}
				else {
					rRange.pcrFore = &m_hecFgColors.crBookmarks;
					rRange.pcrBack = &m_hecBgColors.crBookmarks;
				}
				vRanges.push_back( rRange );
			}
			(*m_vTabs[_sTab].spColors).SetLayer( CAddressColors::MX_L_BOOKMARKS, vRanges );
		}
		catch ( ... ) {
			(*m_vTabs[_sTab].spColors).ClearLayer( CAddressColors::MX_L_BOOKMARKS );
		}
	}

	/**
	 * Gives the matches in the Find Results their colors in every tab, and redraws the tabs whose colors changed.
	 **/
	void CDeusHexMachinaWindow::RefreshFindColors() {
		for ( auto & htTab : m_vTabs ) {
			if ( !htTab.spColors ) { continue; }
			bool bHad = false;
			try {
				std::vector<CAddressColors::MX_RANGE> vRanges;
				for ( const auto & fsSet : m_frFindResults.Sets() ) {
					auto spSource = fsSet.wpSource.lock();
					if ( !spSource || spSource != htTab.pheiInterface ) { continue; }
					CAddressColors::MX_RANGE rRange;
					rRange.bFore = rRange.bBack = true;
					if ( fsSet.bCustomColor ) {
						rRange.crBack = MX_GetRgbValue( fsSet.crBack ) | 0xFF000000;
						rRange.crFore = MX_GetRgbValue( fsSet.crFore ) | 0xFF000000;
						rRange.bFore = fsSet.bCustomFore;
					}
					else {
						rRange.pcrFore = &m_hecFgColors.crFindResults;
						rRange.pcrBack = &m_hecBgColors.crFindResults;
					}
					vRanges.reserve( vRanges.size() + fsSet.vMatches.size() );
					for ( const auto & fmThis : fsSet.vMatches ) {
						rRange.ui64Start = fmThis.ui64Addr;
						rRange.ui64Size = std::max<uint64_t>( fmThis.ui64Size, 1 );
						vRanges.push_back( rRange );
					}
				}
				bHad = !(*htTab.spColors).Empty() || vRanges.size();
				(*htTab.spColors).SetLayer( CAddressColors::MX_L_FIND, vRanges );
			}
			catch ( ... ) {
				(*htTab.spColors).ClearLayer( CAddressColors::MX_L_FIND );
				bHad = true;
			}
			if ( bHad && htTab.phecWidget && htTab.phecWidget->Wnd() ) { ::InvalidateRect( htTab.phecWidget->Wnd(), nullptr, FALSE ); }
		}
	}

	/**
	 * Gets the path under which the bookmarks of a tab are saved.
	 *
	 * \param _sTab The tab.
	 * \return Returns the full path of the file in the tab, or an empty string if the tab is not a file saved on disk.
	 **/
	std::wstring CDeusHexMachinaWindow::BookmarkPath( size_t _sTab ) {
		try {
			const CHexEditorFile * phefFile = FileAt( _sTab );
			if ( !phefFile || phefFile->IsUntitled() ) { return std::wstring(); }
			std::error_code ecErr;
			std::filesystem::path pFull = std::filesystem::absolute( phefFile->Path(), ecErr );
			return ecErr ? phefFile->Path().wstring() : pFull.wstring();
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Finds the tab that shows a data source.
	 *
	 * \param _pheiSource The data source.
	 * \return Returns the index of the tab or SIZE_MAX.
	 **/
	size_t CDeusHexMachinaWindow::TabOf( const CHexEditorInterface * _pheiSource ) const {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			if ( m_vTabs[I].pheiInterface.get() == _pheiSource ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Works out where a Go To goes.  An expression that starts with '+' or '-' moves from the caret; any other is an address as
	 *	shown (with the starting address added).
	 *
	 * \param _swsExpression The expression as typed.
	 * \param _rResult The value of the expression.
	 * \param _ui64Target Receives the address to go to.
	 * \param _bRelative Receives true if the Go To is relative to the caret.
	 * \param _i64Delta Receives how far a relative Go To moves.
	 * \param _swsError Receives a description of the problem on failure.
	 * \return Returns true if the address is in the data.
	 **/
	bool CDeusHexMachinaWindow::GoToTarget( const CSecureWString &_swsExpression, const ee::CExpEvalContainer::EE_RESULT &_rResult,
		uint64_t &_ui64Target, bool &_bRelative, int64_t &_i64Delta, CSecureWString &_swsError ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) {
			_swsError = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		size_t sFirst = 0;
		while ( sFirst < _swsExpression.size() && std::iswspace( _swsExpression[sFirst] ) ) { ++sFirst; }
		_bRelative = sFirst < _swsExpression.size() && (_swsExpression[sFirst] == L'+' || _swsExpression[sFirst] == L'-');
		_i64Delta = 0;
		const uint64_t ui64Size = phecControl->Size();
		if ( _bRelative ) {
			const auto rSigned = ee::CExpEvalContainer::ConvertResult( _rResult, ee::EE_NC_SIGNED );
			if ( rSigned.ncType != ee::EE_NC_SIGNED ) {
				_swsError = _DEC_WS_7F39CD8B_The_given_expression_must_evaluate_to_an_integer_;
				return false;
			}
			_i64Delta = rSigned.u.i64Val;
			const uint64_t ui64Caret = std::min( phecControl->GetCaretAddr(), ui64Size );
			const uint64_t ui64Dist = (_i64Delta < 0) ? (uint64_t( 0 ) - uint64_t( _i64Delta )) : uint64_t( _i64Delta );
			if ( _i64Delta < 0 ? (ui64Dist > ui64Caret) : (ui64Dist > ui64Size - ui64Caret) ) {
				_swsError = _DEC_WS_D08434A5_Address_out_of_range_;
				return false;
			}
			_ui64Target = (_i64Delta < 0) ? (ui64Caret - ui64Dist) : (ui64Caret + ui64Dist);
			return true;
		}
		const auto rCast = ee::CExpEvalContainer::ConvertResult( _rResult, ee::EE_NC_UNSIGNED );
		if ( rCast.ncType != ee::EE_NC_UNSIGNED ) {
			_swsError = _DEC_WS_16D063D0_The_given_expression_must_evaluate_to_an_unsigned_integer_;
			return false;
		}
		const uint64_t ui64Bias = phecControl->StartingAddress();
		if ( rCast.u.ui64Val < ui64Bias || rCast.u.ui64Val - ui64Bias > ui64Size ) {
			_swsError = _DEC_WS_D08434A5_Address_out_of_range_;
			return false;
		}
		_ui64Target = rCast.u.ui64Val - ui64Bias;
		return true;
	}

	/**
	 * Limits a search to the readable parts of a range of a source (process memory), so unallocated memory is skipped.
	 *
	 * \param _heiSource The source.
	 * \param _hfFind The search.
	 * \param _ui64Start The start of the searched range.
	 * \param _ui64End The end of the searched range.
	 **/
	void CDeusHexMachinaWindow::SetFindReadableRanges( const CHexEditorInterface &_heiSource, CHexFind &_hfFind, uint64_t _ui64Start, uint64_t _ui64End ) {
		CHexFind::CRanges rRanges;
		if ( _heiSource.ReadableRanges( _ui64Start, _ui64End, rRanges ) ) { _hfFind.SetReadableRanges( rRanges ); }
	}

	/**
	 * Searches the current tab.  Find Next/Previous selects the match; Find All stores the matches in the Find results.
	 *
	 * \param _fpParms The search.
	 * \param _faAction What to do.
	 * \param _swsStatus Receives a description of the result.
	 * \return Returns true if a match was selected (Find Next/Previous) or if the search was done (Find All, even if nothing
	 *	was found).
	 **/
	bool CDeusHexMachinaWindow::DoFind( const CHexFind::MX_FIND_PARMS &_fpParms, CFindLayout::MX_FIND_ACTION _faAction, CSecureWString &_swsStatus ) {
		auto phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return false; }
		try {
			std::shared_ptr<CHexEditorInterface> spSource = m_vTabs[sTab].pheiInterface;
			phecControl->FlushRealTimeUndo();

			// The view decides the character set of Text and the byte order of numbers and Unicode.
			CHexFind::MX_FIND_PARMS fpParms = _fpParms;
			fpParms.csCharSet = phecControl->GetCharacterSet();
			fpParms.bBigEndian = phecControl->IsBigEndian();
			CHexFind hfFind;
			if ( !hfFind.Compile( fpParms, _swsStatus ) ) { return false; }

			const uint64_t ui64Size = spSource->Size();
			uint64_t ui64Start = 0, ui64End = ui64Size;
			if ( fpParms.bLockToSelection && m_pheiFindLock == spSource.get() ) {
				ui64Start = std::min( fpParms.ui64LockStart, ui64Size );
				ui64End = std::min( ui64Size - ui64Start, fpParms.ui64LockSize ) + ui64Start;
			}
			SetFindReadableRanges( (*spSource), hfFind, ui64Start, ui64End );
			CHexEditorInterface * pheiSource = spSource.get();
			CHexFind::CReader rReader = [pheiSource]( uint64_t _ui64Addr, size_t _sSize, std::vector<uint8_t> &_vDst ) {
				return pheiSource->Read( _ui64Addr, _vDst, _sSize );
			};
			MX_FIND_WAIT fwWait;
			fwWait.Begin( this );
			CHexFind::CProgress pProgress = [&fwWait]( double _dProgress ) { return fwWait.Progress( _dProgress ); };

			// While messages were handled, the tab may have been closed (a process that ended); the control is found again.
			auto fControl = [&]() -> CHexEditorControl * {
				for ( const auto & htTab : m_vTabs ) {
					if ( htTab.pheiInterface == spSource ) { return htTab.phecWidget; }
				}
				return nullptr;
			};

			if ( _faAction == CFindLayout::MX_FA_ALL ) {
				CFindResults::MX_FIND_SET fsSet;
				bool bTooMany = false;
				const bool bStopped = (!hfFind.FindAll( rReader, ui64Start, ui64End, fpParms.bLimit ? fpParms.ui64Limit : 0, fsSet.vMatches, bTooMany, pProgress ) && !bTooMany) ||
					fwWait.bCancel;
				if ( bStopped && fsSet.vMatches.empty() ) {
					_swsStatus = _DEC_WS_CE5EEB4C_The_search_was_stopped_;
					return false;
				}
				phecControl = fControl();
				const size_t sFound = fsSet.vMatches.size();
				const CHexFind::MX_FIND_MATCH fmFirst = sFound ? fsSet.vMatches[0] : CHexFind::MX_FIND_MATCH();
				fsSet.swsQuery = fpParms.swsQuery;
				fsSet.ftType = hfFind.Type();
				fsSet.wpSource = spSource;
				fsSet.swsSourceName = spSource->TabString();
				fsSet.ui64RangeStart = ui64Start;
				fsSet.ui64RangeEnd = ui64End;
				fsSet.bCustomColor = fpParms.bCustomColor;
				fsSet.bCustomFore = fpParms.bCustomFore;
				fsSet.crFore = fpParms.crFore;
				fsSet.crBack = fpParms.crBack;
				fsSet.bTooMany = bTooMany;
				m_frFindResults.Add( std::move( fsSet ), fpParms.bMultipleRanges );
				RefreshFindColors();
				ShowFindResults();

				if ( bStopped ) {
					_swsStatus = _DEC_WS_CE5EEB4C_The_search_was_stopped_;
					if ( sFound == 1 ) { _swsStatus += _DEC_WS_4504A029__1_occurrence_was_found_before_it_stopped_; }
					else {
						_swsStatus += L' ';
						_swsStatus += std::to_wstring( sFound );
						_swsStatus += _DEC_WS_79D8FCFD__occurrences_were_found_before_it_stopped_;
					}
				}
				else if ( bTooMany ) {
					_swsStatus = _DEC_WS_BBA58F10_Stopped_after_the_limit_of_ + std::to_wstring( sFound ) + _DEC_WS_FBEC4128__occurrences_;
				}
				else if ( !sFound ) { _swsStatus = _DEC_WS_01A4AED5_Not_found_; }
				else if ( sFound == 1 ) { _swsStatus = _DEC_WS_3507F809_1_occurrence_found_; }
				else { _swsStatus = std::to_wstring( sFound ) + _DEC_WS_4C8957DE__occurrences_found_; }
				SetStatusBarText( _swsStatus.c_str(), sFound == 0 || bStopped );
				// The first one is selected.
				if ( sFound && phecControl ) { phecControl->SelectRange( fmFirst.ui64Addr, fmFirst.ui64Size ); }
				return true;
			}

			const bool bUp = _faAction == CFindLayout::MX_FA_PREV || (_faAction == CFindLayout::MX_FA_INCREMENTAL && fpParms.bUp);
			uint64_t ui64From;
			if ( _faAction == CFindLayout::MX_FA_INCREMENTAL ) { ui64From = m_ui64FindAnchor; }
			else if ( phecControl->HasSelection() ) {
				// Searching forward starts after the start of the selection (the last match), so the next one is found.
				ui64From = phecControl->GetSelctStartOrCaret() + (bUp ? 0 : 1);
			}
			else { ui64From = phecControl->GetCaretAddr(); }

			CHexFind::MX_FIND_MATCH fmMatch;
			bool bWrapped = false;
			const bool bFound = hfFind.FindNext( rReader, ui64Start, ui64End, ui64From, bUp, fpParms.bWrap, fmMatch, pProgress, bWrapped );
			if ( fwWait.bCancel ) {
				_swsStatus = _DEC_WS_CE5EEB4C_The_search_was_stopped_;
				return false;
			}
			if ( !bFound ) {
				_swsStatus = _DEC_WS_01A4AED5_Not_found_;
				return false;
			}
			phecControl = fControl();
			if ( !phecControl ) { return false; }
			phecControl->SelectRange( fmMatch.ui64Addr, fmMatch.ui64Size );
			const uint64_t ui64Shown = fmMatch.ui64Addr + phecControl->StartingAddress();
			std::wstring wsHex;
			_swsStatus = bWrapped ? _DEC_WS_20207F04_Found_at__wrapped__ : _DEC_WS_3B4C0E0C_Found_at_;
			_swsStatus += std::format( L"{} [{}]", ui64Shown, CUtilities::ToHex( ui64Shown, wsHex, 0 ) );
			return true;
		}
		catch ( ... ) {
			_swsStatus = _DEC_WS_F39F91A5_Out_of_memory_;
			return false;
		}
	}

	/**
	 * Shows the Hex Editor's Expression Evaluator (Tools -> Expression Evaluator), creating it if needed.  If it is docked
	 *	behind other dockables, its tab is selected.
	 **/
	void CDeusHexMachinaWindow::ShowExpEval() {
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( !pmsSplitter ) { return; }
		if ( !m_peeExpEval ) {
			m_peeExpEval = static_cast<CExpEvalWindow *>(CExpressionEvaluatorLayout::CreateExpEvalWindow( pmsSplitter ));
			if ( !m_peeExpEval ) { return; }
			if ( m_pmhMemHack ) {
				m_peeExpEval->SetUpdateSpeed( 1000 / std::max( m_pmhMemHack->Options().dwExpressionRefresh, static_cast<DWORD>(1) ) );
			}
			m_peeExpEval->AddDockTarget( pmsSplitter );
			// [address] reads from the file or process in the current tab.
			m_peeExpEval->SetAddressHandler( ExpAddressHandler, reinterpret_cast<uintptr_t>(this) );
		}
		else {
			pmsSplitter->SelectDocked( m_peeExpEval );
			m_peeExpEval->SetVisible( TRUE );
		}
	}

	/**
	 * Handles WM_DESTROY.  The positions and arrangement of the window are stored in the settings (when the window is closed
	 *	by itself; when MHS X closes, the main window stores them first).
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::Destroy() {
		if ( !InDestructor() && !m_bUiCaptured ) { CaptureUiState(); }
		ReleaseEditors();
		return CMainWindow::Destroy();
	}

	/**
	 * Makes every hex control stop using its file and forgets the controls (when they are about to be destroyed).
	 **/
	void CDeusHexMachinaWindow::ReleaseEditors() {
		for ( auto I = m_vTabs.size(); I--; ) {
			if ( m_vTabs[I].phecWidget ) {
				m_vTabs[I].phecWidget->ReleaseStream();
				m_vTabs[I].phecWidget = nullptr;
			}
		}
	}

	/**
	 * Stores the position and arrangement of the window, its dockables, and the Inspector settings in the settings.
	 **/
	void CDeusHexMachinaWindow::CaptureUiState() {
		if ( !m_pmhMemHack ) { return; }
		try {
			CUiState & usState = m_pmhMemHack->UiState();
			CUiState::CaptureWindow( this, MultiSplitter(), KnownDockables(), usState.wHexEditor );
			usState.sInspector = m_isInspectorSettings;
			usState.bHaveInspector = true;
			CaptureHexSettings( usState.hsHexSettings );
			m_bUiCaptured = true;
		}
		catch ( ... ) {}
	}

	/**
	 * Stores the fonts, colors, and view settings of the Hex Editor.
	 *
	 * \param _hsSettings Receives the settings.
	 **/
	void CDeusHexMachinaWindow::CaptureHexSettings( CUiState::MX_HEX_SETTINGS &_hsSettings ) const {
		try {
			CUiState::MX_HEX_SETTINGS hsTmp;
			const std::vector<MX_STYLE_FIELD> vFields = MX_StyleFields();
			for ( size_t I = 0; I < CHexEditorControl::MX_EA_TOTAL; ++I ) {
				std::vector<CUiState::MX_SAVED_VALUE> vValues;
				for ( const auto & sfField : vFields ) {
					vValues.push_back( CUiState::MX_SAVED_VALUE( sfField.sName, sfField.pfGet( m_sOptions[I] ) ) );
				}
				hsTmp.vStyles.push_back( std::move( vValues ) );
			}
			CaptureFont( m_fsFixedRowFont, hsTmp.sfFixedRowFont );
			CaptureFont( m_fsTextViewFont, hsTmp.sfTextViewFont );

#define MX_COLOR( NAME, TEXTNAME, FG, BG )																											\
	hsTmp.vColors.push_back( CUiState::MX_SAVED_COLOR{ std::wstring( TEXTNAME ), m_hecFgColors.cr ## NAME, m_hecBgColors.cr ## NAME } );
#include "MXHexEditorColorImpl.h"
#undef MX_COLOR

			hsTmp.bValid = true;
			_hsSettings = std::move( hsTmp );
		}
		catch ( ... ) {}
	}

	/**
	 * Applies the saved colors and view settings of the Hex Editor (before any views are created).
	 **/
	void CDeusHexMachinaWindow::ApplyHexSettings() {
		if ( !m_pmhMemHack ) { return; }
		try {
			const CUiState::MX_HEX_SETTINGS & hsSettings = m_pmhMemHack->UiState().hsHexSettings;
			if ( !hsSettings.bValid ) { return; }
			const std::vector<MX_STYLE_FIELD> vFields = MX_StyleFields();
			for ( size_t I = 0; I < CHexEditorControl::MX_EA_TOTAL && I < hsSettings.vStyles.size(); ++I ) {
				CHexEditorControl::MX_STYLE & sStyle = m_sOptions[I];
				for ( const auto & svValue : hsSettings.vStyles[I] ) {
					for ( const auto & sfField : vFields ) {
						if ( sfField.sName == svValue.first ) {
							if ( std::isfinite( svValue.second ) ) {
								sfField.pfSet( sStyle, std::clamp( svValue.second, sfField.dMin, sfField.dMax ) );
							}
							break;
						}
					}
				}
				if ( sStyle.mmMiniMap.cColors > CMiniMap::MX_C_TWILIGHTSHIFTED && sStyle.mmMiniMap.cColors != CMiniMap::MX_C_CUSTOM ) {
					sStyle.mmMiniMap.cColors = CMiniMap::MX_C_NONE;
				}
				if ( sStyle.uiGroupSize == 0 || sStyle.uiBytesPerRow % sStyle.uiGroupSize ) { sStyle.uiGroupSize = 1; }
			}

#define MX_COLOR( NAME, TEXTNAME, FG, BG )																											\
	{																																				\
		const std::wstring wsName = TEXTNAME;																										\
		for ( const auto & scColor : hsSettings.vColors ) {																							\
			if ( scColor.wsName == wsName ) {																										\
				m_hecFgColors.cr ## NAME = scColor.crFore;																							\
				m_hecBgColors.cr ## NAME = scColor.crBack;																							\
				break;																																\
			}																																		\
		}																																			\
	}
#include "MXHexEditorColorImpl.h"
#undef MX_COLOR
		}
		catch ( ... ) {}
	}

	/**
	 * Applies a saved font to one of the Hex Editor's fonts.  If the saved font cannot be created, the default font is used.
	 *
	 * \param _fsSet The font to change.
	 * \param _sfFont The saved font.
	 **/
	void CDeusHexMachinaWindow::ApplySavedFont( CHexEditorControl::MX_FONT_SET &_fsSet, const CUiState::MX_SAVED_FONT &_sfFont ) {
		if ( !_sfFont.bValid || _sfFont.wsFace.empty() || _sfFont.wsFace.size() >= LF_FACESIZE || _sfFont.i32PointSize < 1 ) { return; }
		LOGFONTW lfFont = _fsSet.lfFontParms;
		if ( ::wcsncpy_s( lfFont.lfFaceName, _sfFont.wsFace.c_str(), _TRUNCATE ) != 0 ) { return; }
		lfFont.lfHeight = -::MulDiv( _sfFont.i32PointSize, m_wDpiY ? m_wDpiY : USER_DEFAULT_SCREEN_DPI, 72 );
		lfFont.lfWidth = 0;
		lfFont.lfWeight = _sfFont.i32Weight;
		lfFont.lfItalic = _sfFont.ui8Italic;
		lfFont.lfUnderline = _sfFont.ui8Underline;
		lfFont.lfStrikeOut = _sfFont.ui8StrikeOut;
		lfFont.lfCharSet = _sfFont.ui8CharSet;
		lfFont.lfQuality = _sfFont.ui8Quality;
		lfFont.lfPitchAndFamily = _sfFont.ui8PitchAndFamily;
		if ( _fsSet.fFont.CreateFontIndirectW( &lfFont ) ) {
			_fsSet.lfFontParms = lfFont;
			_fsSet.i32PointSize = _sfFont.i32PointSize;
		}
		else {
			CHexEditorControl::ChooseDefaultFont( _fsSet, m_wDpiY, Wnd() );
		}
	}

	/**
	 * Stores one of the Hex Editor's fonts.
	 *
	 * \param _fsSet The font.
	 * \param _sfFont Receives the font.
	 **/
	void CDeusHexMachinaWindow::CaptureFont( const CHexEditorControl::MX_FONT_SET &_fsSet, CUiState::MX_SAVED_FONT &_sfFont ) {
		const size_t sLen = ::wcsnlen( _fsSet.lfFontParms.lfFaceName, LF_FACESIZE );
		if ( !sLen || sLen >= LF_FACESIZE || _fsSet.i32PointSize < 1 ) { return; }
		CUiState::MX_SAVED_FONT sfTmp;
		sfTmp.wsFace.assign( _fsSet.lfFontParms.lfFaceName, sLen );
		sfTmp.i32PointSize = _fsSet.i32PointSize;
		sfTmp.i32Weight = _fsSet.lfFontParms.lfWeight;
		sfTmp.ui8Italic = _fsSet.lfFontParms.lfItalic;
		sfTmp.ui8Underline = _fsSet.lfFontParms.lfUnderline;
		sfTmp.ui8StrikeOut = _fsSet.lfFontParms.lfStrikeOut;
		sfTmp.ui8CharSet = _fsSet.lfFontParms.lfCharSet;
		sfTmp.ui8Quality = _fsSet.lfFontParms.lfQuality;
		sfTmp.ui8PitchAndFamily = _fsSet.lfFontParms.lfPitchAndFamily;
		sfTmp.bValid = true;
		_sfFont = std::move( sfTmp );
	}

	/**
	 * Gets the dockables the window can have, with the ones that are open.
	 *
	 * \return Returns the control IDs of the dockables and the dockables (nullptr for the ones that are closed).
	 **/
	std::vector<CUiState::MX_KNOWN_DOCKABLE> CDeusHexMachinaWindow::KnownDockables() {
		std::vector<CUiState::MX_KNOWN_DOCKABLE> vRet;
		try {
			vRet.push_back( CUiState::MX_KNOWN_DOCKABLE( WORD( CInspectorLayout::MX_II_MAINWINDOW ), m_piInspector ) );
			vRet.push_back( CUiState::MX_KNOWN_DOCKABLE( WORD( CExpressionEvaluatorLayout::MX_EE_MAINWINDOW ), m_peeExpEval ) );
			vRet.push_back( CUiState::MX_KNOWN_DOCKABLE( WORD( CFindResultsLayout::MX_FRI_MAINWINDOW ), m_pfrwFindResults ) );
			vRet.push_back( CUiState::MX_KNOWN_DOCKABLE( WORD( CBookmarksLayout::MX_BKW_MAINWINDOW ), m_pbwBookmarks ) );
		}
		catch ( ... ) {}
		return vRet;
	}

	/**
	 * Rebuilds File -> Open Recent from the recent files, if a menu is the File menu.
	 *
	 * \param _hMenu The menu being opened.
	 **/
	void CDeusHexMachinaWindow::UpdateRecentMenu( HMENU _hMenu ) {
		int iPos = -1;
		for ( int I = ::GetMenuItemCount( _hMenu ); --I >= 0; ) {
			if ( ::GetMenuItemID( _hMenu, I ) == Layout::MX_M_FILE_OPENRECENT || (m_hRecentMenu && ::GetSubMenu( _hMenu, I ) == m_hRecentMenu) ) {
				iPos = I;
				break;
			}
		}
		if ( iPos < 0 ) { return; }
		try {
			wchar_t wszText[256] = {};
			::GetMenuStringW( _hMenu, UINT( iPos ), wszText, int( std::size( wszText ) ), MF_BYPOSITION );
			::DeleteMenu( _hMenu, UINT( iPos ), MF_BYPOSITION );
			m_hRecentMenu = NULL;

			const std::vector<CSecureWString> vList = m_pmhMemHack ? m_pmhMemHack->UiState().vRecentFiles : std::vector<CSecureWString>();
			HMENU hNew = vList.size() ? ::CreatePopupMenu() : NULL;
			if ( !hNew ) {
				::InsertMenuW( _hMenu, UINT( iPos ), MF_BYPOSITION | MF_STRING | MF_GRAYED, Layout::MX_M_FILE_OPENRECENT, wszText );
				return;
			}
			for ( size_t I = 0; I < vList.size(); ++I ) {
				std::wstring wsItem;
				if ( I < 10 ) {
					wsItem.push_back( L'&' );
					wsItem.push_back( wchar_t( L'0' + ((I + 1) % 10) ) );
					wsItem.push_back( L' ' );
				}
				// Ampersands in the path are not shortcuts.
				for ( wchar_t wcThis : std::wstring( vList[I].c_str() ) ) {
					if ( wcThis == L'&' ) { wsItem.push_back( L'&' ); }
					wsItem.push_back( wcThis );
				}
				::AppendMenuW( hNew, MF_STRING, UINT_PTR( Layout::MX_M_SHOW_RECENT_BASE + I ), wsItem.c_str() );
			}
			::AppendMenuW( hNew, MF_SEPARATOR, 0, nullptr );
			::AppendMenuW( hNew, MF_STRING, UINT_PTR( Layout::MX_M_FILE_CLEAR_RECENT ), _DEC_WS_D1DF8A04__Clear_Recent_Files.c_str() );
			if ( !::InsertMenuW( _hMenu, UINT( iPos ), MF_BYPOSITION | MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(hNew), wszText ) ) {
				::DestroyMenu( hNew );
				::InsertMenuW( _hMenu, UINT( iPos ), MF_BYPOSITION | MF_STRING | MF_GRAYED, Layout::MX_M_FILE_OPENRECENT, wszText );
				return;
			}
			m_hRecentMenu = hNew;
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the Inspector (Tools -> Inspector), creating it if needed.  A new Inspector is docked on the right (if docking is
	 *	allowed).  If it is docked behind other dockables, its tab is selected.
	 **/
	void CDeusHexMachinaWindow::ShowInspector() {
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( !pmsSplitter ) { return; }
		if ( !m_piInspector ) {
			m_piInspector = static_cast<CInspectorWindow *>(CInspectorLayout::CreateInspectorWindow( pmsSplitter ));
			if ( !m_piInspector ) { return; }
			m_piInspector->AddDockTarget( pmsSplitter );
			m_piInspector->SetHost( this );
			if ( m_isInspectorSettings.bAllowDocking ) {
				m_piInspector->DockTo( pmsSplitter, CDockTarget::LSW_AT_RIGHT, pmsSplitter->RootId() );
			}
			m_piInspector->Refresh();
		}
		else {
			pmsSplitter->SelectDocked( m_piInspector );
			m_piInspector->SetVisible( TRUE );
			m_piInspector->Refresh();
		}
	}

	/**
	 * Gets the data at the inspected address of the current view (the start of the selection, or the caret).
	 *
	 * \param _isSource Receives the data.
	 * \param _sMaxBytes The most bytes to read.
	 * \return Returns false if there is no data to inspect.
	 **/
	bool CDeusHexMachinaWindow::InspectorSource( MX_INSPECTOR_SOURCE &_isSource, size_t _sMaxBytes ) {
		_isSource = MX_INSPECTOR_SOURCE();
		CHexEditorControl * phecControl = CurrentEditor();
		const size_t sTab = CurrentTab();
		if ( !phecControl || sTab >= m_vTabs.size() || !m_vTabs[sTab].pheiInterface ) { return false; }
		CHexEditorInterface * pheiData = m_vTabs[sTab].pheiInterface.get();
		try {
			_isSource.ui64Address = phecControl->GetSelctStartOrCaret();
			_isSource.ui64StartAddress = phecControl->StartingAddress();
			_isSource.ui64Size = pheiData->Size();
			_isSource.bBigEndian = phecControl->IsBigEndian();
			_isSource.bReadOnly = pheiData->ReadOnly();
			if ( _isSource.ui64Address > _isSource.ui64Size ) { return false; }
			const uint64_t ui64Avail = _isSource.ui64Size - _isSource.ui64Address;
			const size_t sRead = static_cast<size_t>(std::min<uint64_t>( ui64Avail, _sMaxBytes ));
			if ( sRead ) {
				if ( !pheiData->Read( _isSource.ui64Address, _isSource.vBytes, sRead ) ) { _isSource.vBytes.clear(); }
				if ( _isSource.vBytes.size() > sRead ) { _isSource.vBytes.resize( sRead ); }
			}
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Writes a value typed into the Inspector into the current view, as one Undo step.
	 *
	 * \param _ui64Address The address of the value, relative to the data.
	 * \param _ui64OldSize The number of bytes the value currently uses.
	 * \param _vBytes The new bytes.
	 * \param _bString If true, the value is a string (its size can change in Insert mode).
	 * \param _swsStatus Receives a message for the status bar.
	 * \return Returns true if the value was written.
	 **/
	bool CDeusHexMachinaWindow::InspectorWrite( uint64_t _ui64Address, uint64_t _ui64OldSize, const std::vector<uint8_t> &_vBytes,
		bool _bString, CSecureWString &_swsStatus ) {
		CHexEditorControl * phecControl = CurrentEditor();
		if ( !phecControl ) {
			_swsStatus = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		const bool bRet = phecControl->ReplaceBytes( _ui64Address, _ui64OldSize, _vBytes, _bString, _swsStatus );
		UpdateStatusBar_PosValue_StartSize();
		return bRet;
	}

	/**
	 * Moves the caret of the current view to an address (Go to Address in the Inspector).
	 *
	 * \param _ui64Address The address, relative to the data.
	 **/
	void CDeusHexMachinaWindow::InspectorGoTo( uint64_t _ui64Address ) {
		CHexEditorControl * phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();
		phecControl->SetCaretAddr( std::min( _ui64Address, phecControl->Size() ) );
		::SetFocus( phecControl->Wnd() );
	}

	/**
	 * Selects the bytes of a value clicked in the Inspector.  The start of the selection (the inspected address) does not change.
	 *
	 * \param _ui64Address The address of the first byte, relative to the data.
	 * \param _ui64Size The number of bytes.
	 **/
	void CDeusHexMachinaWindow::InspectorSelect( uint64_t _ui64Address, uint64_t _ui64Size ) {
		CHexEditorControl * phecControl = CurrentEditor();
		if ( !phecControl || !_ui64Size ) { return; }
		const uint64_t ui64Size = phecControl->Size();
		if ( _ui64Address >= ui64Size ) { return; }
		phecControl->FlushRealTimeUndo();
		phecControl->SelectRange( _ui64Address, std::min( _ui64Size, ui64Size - _ui64Address ) );
	}

	/**
	 * Shows a message from the Inspector in the status bar.
	 *
	 * \param _swsText The message.
	 * \param _bWarning If true, the message is a warning.
	 **/
	void CDeusHexMachinaWindow::InspectorStatus( const CSecureWString &_swsText, bool _bWarning ) {
		SetStatusBarText( _swsText.c_str(), _bWarning );
	}

	/**
	 * Shows the Find Results window (Tools -> Find Results, and after Find All), creating it if needed.  A new one is docked
	 *	along the bottom.  If it is docked behind other dockables, its tab is selected.
	 **/
	void CDeusHexMachinaWindow::ShowFindResults() {
		CMultiSplitter * pmsSplitter = MultiSplitter();
		if ( !pmsSplitter ) { return; }
		if ( !m_pfrwFindResults ) {
			m_pfrwFindResults = static_cast<CFindResultsWindow *>(CFindResultsLayout::CreateFindResultsWindow( pmsSplitter ));
			if ( !m_pfrwFindResults ) { return; }
			m_pfrwFindResults->AddDockTarget( pmsSplitter );
			m_pfrwFindResults->SetHost( this );
			m_pfrwFindResults->DockTo( pmsSplitter, CDockTarget::LSW_AT_BOTTOM, pmsSplitter->RootId() );
		}
		else {
			pmsSplitter->SelectDocked( m_pfrwFindResults );
			m_pfrwFindResults->SetVisible( TRUE );
		}
		m_pfrwFindResults->Refresh( false );
	}

	/**
	 * Removes every result.
	 **/
	void CDeusHexMachinaWindow::FindResultsClear() {
		m_frFindResults.Clear();
		RefreshFindColors();
	}

	/**
	 * Shows a result: the tab of its data is made current and the result is selected.
	 *
	 * \param _pheiSource The data that was searched.
	 * \param _ui64Addr The address of the result.
	 * \param _ui64Size The size of the result.
	 **/
	void CDeusHexMachinaWindow::FindResultsSelect( const CHexEditorInterface * _pheiSource, uint64_t _ui64Addr, uint64_t _ui64Size ) {
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			if ( m_vTabs[I].pheiInterface.get() != _pheiSource || !m_vTabs[I].phecWidget ) { continue; }
			auto ptTab = Tab();
			if ( ptTab && size_t( ptTab->GetCurSel() ) != I ) {
				ptTab->SetCurSel( int( I ) );
				TabSelChanged( ptTab, int( I ), nullptr );
			}
			CHexEditorControl * phecControl = m_vTabs[I].phecWidget;
			if ( _ui64Addr > phecControl->Size() ) {
				SetStatusBarText( _DEC_WS_D08434A5_Address_out_of_range_.c_str(), true );
				return;
			}
			phecControl->SelectRange( _ui64Addr, _ui64Size );
			phecControl->EnsureVisible( _ui64Addr );
			UpdateStatusBar_PosValue_StartSize();
			return;
		}
		SetStatusBarText( _DEC_WS_BA008C99_The_data_of_this_result_is_no_longer_open_.c_str(), true );
	}

	/**
	 * Gets the starting address of the view of some data (the number added to the addresses shown).
	 *
	 * \param _pheiSource The data.
	 * \return Returns the starting address, or 0.
	 **/
	uint64_t CDeusHexMachinaWindow::FindResultsStartingAddress( const CHexEditorInterface * _pheiSource ) {
		for ( const auto & htTab : m_vTabs ) {
			if ( htTab.pheiInterface.get() == _pheiSource && htTab.phecWidget ) { return htTab.phecWidget->StartingAddress(); }
		}
		return 0;
	}

	/**
	 * Gets the data of the current tab.
	 *
	 * \return Returns the data of the current tab, or nullptr.
	 **/
	const CHexEditorInterface * CDeusHexMachinaWindow::FindResultsCurrentSource() {
		const size_t sTab = CurrentTab();
		return (sTab < m_vTabs.size()) ? m_vTabs[sTab].pheiInterface.get() : nullptr;
	}

	/**
	 * Shows a message from the Find Results window in the status bar.
	 *
	 * \param _swsText The message.
	 * \param _bWarning If true, the message is a warning.
	 **/
	void CDeusHexMachinaWindow::FindResultsStatus( const CSecureWString &_swsText, bool _bWarning ) {
		SetStatusBarText( _swsText.c_str(), _bWarning );
	}

	/**
	 * Shows the Insert Bytes, Overwrite Bytes, or Set File Size dialog and carries out what was entered.
	 *
	 * \param _ebmMode Which dialog.
	 **/
	void CDeusHexMachinaWindow::EditBytes( CEditBytesLayout::MX_EDIT_BYTES_MODE _ebmMode ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();
		if ( !phecControl->CanWrite() ) {
			SetStatusBarText( _DEC_WS_D4FFE2E0_File_is_Read_Only.c_str(), true );
			return;
		}
		if ( _ebmMode != CEditBytesLayout::MX_EBM_OVERWRITE && !phecControl->CanResize() ) {
			SetStatusBarText( _DEC_WS_AB5905FA_The_size_of_this_data_cannot_change_.c_str(), true );
			return;
		}
		try {
			CEditBytesLayout::MX_EDIT_BYTES_PARMS ebpParms = m_ebpEditBytes;
			ebpParms.ebmMode = _ebmMode;
			ebpParms.ui64DataSize = phecControl->Size();
			ebpParms.ui64Bias = phecControl->StartingAddress();
			ebpParms.bCanGrow = phecControl->CanResize();
			if ( !m_bEditBytesUsed ) {
				ebpParms.bHex = phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_HEX ||
					phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_SHORT_HEX;
				ebpParms.ui64Size = 1;
			}
			ebpParms.ui64Start = phecControl->GetSelctStartOrCaret();
			if ( _ebmMode == CEditBytesLayout::MX_EBM_OVERWRITE && phecControl->HasSelection() ) {
				std::vector<MX_SEL_RANGE> vRanges;
				uint64_t ui64Start = UINT64_MAX, ui64End = 0;
				for ( uint64_t I = 0; phecControl->GatherSelection( vRanges, 1024ULL * 1024ULL, I ) && vRanges.size(); ++I ) {
					for ( const auto &srThis : vRanges ) {
						ui64Start = std::min( ui64Start, srThis.ui64Start );
						ui64End = std::max( ui64End, srThis.ui64Start + srThis.ui64Size );
					}
				}
				if ( ui64Start < ui64End ) {
					ebpParms.ui64Start = ui64Start;
					ebpParms.ui64Size = ui64End - ui64Start;
				}
			}
			if ( !CEditBytesLayout::CreateEditBytesDialog( this, ebpParms ) ) { return; }

			m_ebpEditBytes.bHex = ebpParms.bHex;
			m_ebpEditBytes.ui8Value = ebpParms.ui8Value;
			if ( _ebmMode != CEditBytesLayout::MX_EBM_SET_SIZE ) {
				m_ebpEditBytes.bEnd = ebpParms.bEnd;
				m_ebpEditBytes.ui64Size = ebpParms.ui64Size;
			}
			else if ( !m_bEditBytesUsed ) {
				m_ebpEditBytes.ui64Size = 1;
			}
			m_bEditBytesUsed = true;

			phecControl = CurrentEditor();
			if ( !phecControl ) { return; }
			HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			CSecureWString swsMsg;
			bool bOk;
			if ( _ebmMode == CEditBytesLayout::MX_EBM_SET_SIZE ) {
				bOk = phecControl->SetDataSize( ebpParms.ui64Size, ebpParms.ui8Value, swsMsg );
			}
			else {
				bOk = phecControl->FillBytes( ebpParms.ui64Start, ebpParms.ui64Size, ebpParms.ui8Value, _ebmMode == CEditBytesLayout::MX_EBM_INSERT, swsMsg );
			}
			::SetCursor( hOld );
			LSW_SETREDRAW srRedraw( StatusBar() );
			SetStatusBarText( swsMsg.c_str(), !bOk );
			UpdateStatusBar_PosValue_StartSize();
			UpdateStatusBar_Size();
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Inserts a file at the caret (Insert File) or writes it over the bytes at the caret (Overwrite File).
	 *
	 * \param _bInsert If true, the file is inserted.
	 **/
	void CDeusHexMachinaWindow::InsertOverwriteFile( bool _bInsert ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl || !m_pmhMemHack ) { return; }
		phecControl->FlushRealTimeUndo();
		if ( !phecControl->CanWrite() ) {
			SetStatusBarText( _DEC_WS_D4FFE2E0_File_is_Read_Only.c_str(), true );
			return;
		}
		if ( _bInsert && !phecControl->CanResize() ) {
			SetStatusBarText( _DEC_WS_AB5905FA_The_size_of_this_data_cannot_change_.c_str(), true );
			return;
		}
		try {
			OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
			CSecureWString szFileName;
			szFileName.resize( 0xFFFF + 2 );
			CSecureWString wsFilter = _DEC_WS_6331FDE9_All_Files_______0____0;
			CSecureWString wsTitle = _bInsert ? _DEC_WS_7FE51469_Insert_File : _DEC_WS_436AA476_Overwrite_File;
			const std::wstring wsDir = m_pmhMemHack->Options().heHexEditorOptions.wsLastOpenFileDirectory;
			ofnOpenFile.hwndOwner = Wnd();
			ofnOpenFile.lpstrFilter = wsFilter.c_str();
			ofnOpenFile.lpstrFile = szFileName.data();
			ofnOpenFile.nMaxFile = DWORD( szFileName.size() );
			ofnOpenFile.lpstrTitle = wsTitle.c_str();
			ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
			ofnOpenFile.lpstrInitialDir = wsDir.c_str();
			if ( !::GetOpenFileNameW( &ofnOpenFile ) ) { return; }
			{
				auto oOptions = m_pmhMemHack->Options();
				oOptions.heHexEditorOptions.wsLastOpenFileDirectory = std::filesystem::path( ofnOpenFile.lpstrFile ).remove_filename().generic_wstring();
				m_pmhMemHack->SetOptions( oOptions );
			}

			std::vector<uint8_t> vBytes;
			{
				CFile fFile;
				if ( !fFile.OpenFile( ofnOpenFile.lpstrFile, TRUE ) ) {
					SetStatusBarText( _DEC_WS_8A93A0B1_The_file_could_not_be_opened_.c_str(), true );
					return;
				}
				const UINT64 ui64Size = fFile.Size();
				constexpr UINT64 ui64Max = 1024ULL * 1024ULL * 1024ULL;
				if ( ui64Size > ui64Max ) {
					SetStatusBarText( _DEC_WS_5258A666_The_file_is_too_large_to_insert__the_limit_is_1_GB__.c_str(), true );
					return;
				}
				if ( !ui64Size ) {
					SetStatusBarText( _DEC_WS_269F54C3_The_file_is_empty_.c_str(), true );
					return;
				}
				vBytes.resize( size_t( ui64Size ) );
				size_t sDone = 0;
				while ( sDone < vBytes.size() ) {
					const DWORD dwThis = DWORD( std::min<size_t>( vBytes.size() - sDone, 64ULL * 1024ULL * 1024ULL ) );
					DWORD dwRead = 0;
					fFile.Read( vBytes.data() + sDone, dwThis, &dwRead );
					if ( dwRead != dwThis ) {
						SetStatusBarText( _DEC_WS_56C7200E_The_file_could_not_be_read_.c_str(), true );
						return;
					}
					sDone += dwRead;
				}
			}

			phecControl = CurrentEditor();
			if ( !phecControl ) { return; }
			HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			CSecureWString swsMsg;
			const bool bOk = phecControl->WriteData( phecControl->GetSelctStartOrCaret(), vBytes, _bInsert, swsMsg );
			::SetCursor( hOld );
			LSW_SETREDRAW srRedraw( StatusBar() );
			SetStatusBarText( swsMsg.c_str(), !bOk );
			UpdateStatusBar_PosValue_StartSize();
			UpdateStatusBar_Size();
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Shows the Paste Special dialog and pastes the clipboard format chosen.
	 **/
	void CDeusHexMachinaWindow::PasteSpecial() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();
		if ( !phecControl->CanWrite() ) {
			SetStatusBarText( _DEC_WS_D4FFE2E0_File_is_Read_Only.c_str(), true );
			return;
		}
		try {
			CPasteSpecialLayout::MX_PASTE_SPECIAL_PARMS pspParms;
			pspParms.uiFormat = m_uiPasteSpecialFormat;
			if ( !CPasteSpecialLayout::CreatePasteSpecialDialog( this, pspParms ) ) { return; }
			m_uiPasteSpecialFormat = pspParms.uiFormat;
			phecControl = CurrentEditor();
			if ( !phecControl ) { return; }
			CSecureWString swsMsg;
			const bool bOk = phecControl->PasteBytes( std::move( pspParms.vBytes ), swsMsg );
			LSW_SETREDRAW srRedraw( StatusBar() );
			SetStatusBarText( swsMsg.c_str(), !bOk );
			UpdateStatusBar_PosValue_StartSize();
			UpdateStatusBar_Size();
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Asks for a color and pastes it as text ("#RRGGBB") at the caret (Insert Color).
	 **/
	void CDeusHexMachinaWindow::InsertColor() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();
		if ( !phecControl->CanWrite() ) {
			SetStatusBarText( _DEC_WS_D4FFE2E0_File_is_Read_Only.c_str(), true );
			return;
		}
		try {
			CHOOSECOLORW ccColor = { sizeof( ccColor ) };
			ccColor.hwndOwner = Wnd();
			ccColor.rgbResult = m_crInsertColor;
			ccColor.lpCustColors = m_crCustomColors;
			ccColor.Flags = CC_FULLOPEN | CC_RGBINIT | CC_ANYCOLOR;
			if ( !::ChooseColorW( &ccColor ) ) { return; }
			m_crInsertColor = ccColor.rgbResult;

			static const wchar_t wcDigits[] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F' };
			const BYTE bRgb[] = { GetRValue( m_crInsertColor ), GetGValue( m_crInsertColor ), GetBValue( m_crInsertColor ) };
			std::wstring wsText( 1, L'#' );
			for ( auto bThis : bRgb ) {
				wsText.push_back( wcDigits[bThis>>4] );
				wsText.push_back( wcDigits[bThis&0xF] );
			}
			phecControl = CurrentEditor();
			if ( !phecControl ) { return; }
			std::vector<uint8_t> vBytes;
			if ( !CCopyPasteManager::TextToBytes( wsText.c_str(), wsText.size(), phecControl->GetCharacterSet(), vBytes, phecControl->IsBigEndian() ) ) {
				SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
				return;
			}
			CSecureWString swsMsg;
			const bool bOk = phecControl->PasteBytes( std::move( vBytes ), swsMsg );
			LSW_SETREDRAW srRedraw( StatusBar() );
			SetStatusBarText( swsMsg.c_str(), !bOk );
			UpdateStatusBar_PosValue_StartSize();
			UpdateStatusBar_Size();
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Pastes the current date and time as text at the caret (Insert Date/Time).
	 **/
	void CDeusHexMachinaWindow::InsertDateTime() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->FlushRealTimeUndo();
		if ( !phecControl->CanWrite() ) {
			SetStatusBarText( _DEC_WS_D4FFE2E0_File_is_Read_Only.c_str(), true );
			return;
		}
		try {
			// The short date and the time, as the user's locale writes them.
			SYSTEMTIME stNow;
			::GetLocalTime( &stNow );
			wchar_t wcDate[128] = {}, wcTime[128] = {};
			const int iDate = ::GetDateFormatEx( LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &stNow, nullptr, wcDate, int( std::size( wcDate ) ), nullptr );
			const int iTime = ::GetTimeFormatEx( LOCALE_NAME_USER_DEFAULT, 0, &stNow, nullptr, wcTime, int( std::size( wcTime ) ) );
			std::wstring wsText;
			if ( iDate > 1 ) { wsText.append( wcDate, size_t( iDate - 1 ) ); }
			if ( iTime > 1 ) {
				if ( wsText.size() ) { wsText.push_back( L' ' ); }
				wsText.append( wcTime, size_t( iTime - 1 ) );
			}
			if ( wsText.empty() ) { return; }
			std::vector<uint8_t> vBytes;
			if ( !CCopyPasteManager::TextToBytes( wsText.c_str(), wsText.size(), phecControl->GetCharacterSet(), vBytes, phecControl->IsBigEndian() ) ) {
				SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
				return;
			}
			CSecureWString swsMsg;
			const bool bOk = phecControl->PasteBytes( std::move( vBytes ), swsMsg );
			LSW_SETREDRAW srRedraw( StatusBar() );
			SetStatusBarText( swsMsg.c_str(), !bOk );
			UpdateStatusBar_PosValue_StartSize();
			UpdateStatusBar_Size();
		}
		catch ( ... ) {
			SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
		}
	}

	/**
	 * Informs that a child was removed from a child control (or from this one).  Forgets the Expression Evaluator when it is
	 *	closed.
	 *
	 * \param _pwChild The child that was removed.
	 **/
	void CDeusHexMachinaWindow::ChildWasRemoved( const CWidget * _pwChild ) {
		if ( m_peeExpEval && static_cast<const CWidget *>(m_peeExpEval) == _pwChild ) { m_peeExpEval = nullptr; }
		if ( m_piInspector && static_cast<const CWidget *>(m_piInspector) == _pwChild ) { m_piInspector = nullptr; }
		if ( m_pfrwFindResults && static_cast<const CWidget *>(m_pfrwFindResults) == _pwChild ) { m_pfrwFindResults = nullptr; }
		if ( m_pbwBookmarks && static_cast<const CWidget *>(m_pbwBookmarks) == _pwChild ) { m_pbwBookmarks = nullptr; }
		if ( m_pebEmulatorBar && static_cast<const CWidget *>(m_pebEmulatorBar) == _pwChild ) { m_pebEmulatorBar = nullptr; }
		for ( auto & htTab : m_vTabs ) {
			if ( htTab.phecWidget && static_cast<const CWidget *>(htTab.phecWidget) == _pwChild ) { htTab.phecWidget = nullptr; }
		}
		lsw::CMainWindow::ChildWasRemoved( _pwChild );
	}

	/**
	 * Reads values for the Expression Evaluator's [address] expressions from the current tab.  Addresses are those shown (they
	 *	include the starting address), and values are read in the byte order of the view.
	 *
	 * \param _ui64Address The address.
	 * \param _ctType The type to read.
	 * \param _uiptrData The CDeusHexMachinaWindow.
	 * \param _peecContainer The expression container.
	 * \param _rResult Receives the value.
	 * \return Returns true if the value was read.
	 **/
	bool __stdcall CDeusHexMachinaWindow::ExpAddressHandler( uint64_t _ui64Address, ee::EE_CAST_TYPES _ctType, uintptr_t _uiptrData,
		ee::CExpEvalContainer * /*_peecContainer*/, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
		_rResult.ncType = ee::EE_NC_INVALID;
		CDeusHexMachinaWindow * pdhmwThis = reinterpret_cast<CDeusHexMachinaWindow *>(_uiptrData);
		if ( !pdhmwThis ) { return false; }
		CHexEditorControl * phecControl = pdhmwThis->CurrentEditor();
		const size_t sTab = pdhmwThis->CurrentTab();
		if ( !phecControl || sTab >= pdhmwThis->m_vTabs.size() || !pdhmwThis->m_vTabs[sTab].pheiInterface ) { return false; }

		size_t sSize;
		switch ( _ctType ) {
			case ee::EE_CT_INT8 : {}								MX_FALLTHROUGH
			case ee::EE_CT_UINT8 : { sSize = 1; break; }
			case ee::EE_CT_INT16 : {}								MX_FALLTHROUGH
			case ee::EE_CT_UINT16 : {}								MX_FALLTHROUGH
			case ee::EE_CT_FLOAT16 : { sSize = 2; break; }
			case ee::EE_CT_INT32 : {}								MX_FALLTHROUGH
			case ee::EE_CT_UINT32 : {}								MX_FALLTHROUGH
			case ee::EE_CT_FLOAT : { sSize = 4; break; }
			case ee::EE_CT_INT64 : {}								MX_FALLTHROUGH
			case ee::EE_CT_UINT64 : {}								MX_FALLTHROUGH
			case ee::EE_CT_DOUBLE : { sSize = 8; break; }
			default : { return false; }
		}
		const uint64_t ui64Bias = phecControl->StartingAddress();
		if ( _ui64Address < ui64Bias ) { return false; }
		try {
			std::vector<uint8_t> vBytes;
			if ( !pdhmwThis->m_vTabs[sTab].pheiInterface->Read( _ui64Address - ui64Bias, vBytes, sSize ) || vBytes.size() < sSize ) { return false; }
			if ( phecControl->IsBigEndian() ) { std::reverse( vBytes.begin(), vBytes.begin() + sSize ); }
			uint64_t ui64Raw = 0;
			std::memcpy( &ui64Raw, vBytes.data(), sSize );
			switch ( _ctType ) {
				case ee::EE_CT_INT8 : {
					_rResult.ncType = ee::EE_NC_SIGNED;
					_rResult.u.i64Val = int8_t( ui64Raw );
					return true;
				}
				case ee::EE_CT_INT16 : {
					_rResult.ncType = ee::EE_NC_SIGNED;
					_rResult.u.i64Val = int16_t( ui64Raw );
					return true;
				}
				case ee::EE_CT_INT32 : {
					_rResult.ncType = ee::EE_NC_SIGNED;
					_rResult.u.i64Val = int32_t( ui64Raw );
					return true;
				}
				case ee::EE_CT_INT64 : {
					_rResult.ncType = ee::EE_NC_SIGNED;
					_rResult.u.i64Val = int64_t( ui64Raw );
					return true;
				}
				case ee::EE_CT_UINT8 : {}							MX_FALLTHROUGH
				case ee::EE_CT_UINT16 : {}							MX_FALLTHROUGH
				case ee::EE_CT_UINT32 : {}							MX_FALLTHROUGH
				case ee::EE_CT_UINT64 : {
					_rResult.ncType = ee::EE_NC_UNSIGNED;
					_rResult.u.ui64Val = ui64Raw;
					return true;
				}
				case ee::EE_CT_FLOAT16 : {
					_rResult.ncType = ee::EE_NC_FLOATING;
					_rResult.u.dVal = ee::CFloat16( uint16_t( ui64Raw ) ).Value();
					return true;
				}
				case ee::EE_CT_FLOAT : {
					float fVal;
					std::memcpy( &fVal, &ui64Raw, sizeof( fVal ) );
					_rResult.ncType = ee::EE_NC_FLOATING;
					_rResult.u.dVal = fVal;
					return true;
				}
				case ee::EE_CT_DOUBLE : {
					_rResult.ncType = ee::EE_NC_FLOATING;
					std::memcpy( &_rResult.u.dVal, &ui64Raw, sizeof( _rResult.u.dVal ) );
					return true;
				}
				default : {}
			}
		}
		catch ( ... ) {}
		_rResult.ncType = ee::EE_NC_INVALID;
		return false;
	}

	/**
	 * Shows the Set Starting Address dialog and sets the address shown for the first byte of the current tab.
	 **/
	void CDeusHexMachinaWindow::ShowSetStartingAddress() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		try {
			CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
			ndpParms.swsHeaderText = _DEC_WS_37FCFE22_Set_Starting_Address;
			ndpParms.swsLabelText = _DEC_WS_598BFEA5_Starting__Address_;
			ndpParms.bShowHexDec = true;
			ndpParms.bHexInput = phecControl->GetAddressGutterFmt() != CHexEditorControl::MX_AF_BYTES_DEC &&
				phecControl->GetAddressGutterFmt() != CHexEditorControl::MX_AF_SHORT_DEC &&
				phecControl->GetAddressGutterFmt() != CHexEditorControl::MX_AF_LINE_NUMBER;
			ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::StartingAddress_Verify;
			ndpParms.pvVerifyParm = this;
			// The current starting address, written the way it will be read.
			const uint64_t ui64Current = phecControl->StartingAddress();
			if ( ndpParms.bHexInput ) {
				const char * pcHex = CUtilities::ToHex( ui64Current, 1, false );
				for ( const char * pcThis = pcHex; pcThis && (*pcThis); ++pcThis ) { ndpParms.swsDefaultText.push_back( wchar_t( (*pcThis) ) ); }
			}
			else {
				ndpParms.swsDefaultText = std::to_wstring( ui64Current );
			}

			if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
				const auto rCast = ee::CExpEvalContainer::ConvertResult( ndpParms.rResult, ee::EE_NC_UNSIGNED );
				phecControl->SetStartingAddress( rCast.u.ui64Val );
				UpdateStatusBar_PosValue_StartSize();
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the Export Hex dialog and writes the current file, process, or selection to a text file in the format chosen.
	 **/
	void CDeusHexMachinaWindow::ExportHex() {
		const size_t sIdx = CurrentTab();
		auto phecControl = CurrentEditor();
		if ( sIdx == SIZE_MAX || !phecControl || !m_vTabs[sIdx].pheiInterface ) { return; }
		CHexEditorInterface * pheiSource = m_vTabs[sIdx].pheiInterface.get();
		try {
			phecControl->FlushRealTimeUndo();

			// The settings last used, with this tab's name, file, and selection.
			CExportHexLayout::MX_EXPORT_HEX_PARMS ehpParms = m_ehpLastExport;
			size_t sTypes = 0;
			const CExportHexLayout::MX_EXPORT_TYPE * petTypes = CExportHexLayout::Types( sTypes );
			if ( ehpParms.ui32Type >= sTypes ) { ehpParms.ui32Type = 0; }
			ehpParms.bHasSelection = phecControl->HasSelection();
			ehpParms.bSelection = ehpParms.bHasSelection;
			ehpParms.bHexInput = phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_HEX ||
				phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_SHORT_HEX;

			std::filesystem::path pDefault;
			if ( CHexEditorFile * phefFile = FileAt( sIdx ) ) {
				ehpParms.wsSourceName = phefFile->IsUntitled() ? std::wstring( phefFile->DisplayName() ) : phefFile->Path().wstring();
				pDefault = phefFile->IsUntitled() ? std::filesystem::path( static_cast<const std::wstring &>(phefFile->DisplayName()) ) : phefFile->Path();
			}
			else {
				// A process: its name, without anything a file name cannot hold.
				std::wstring wsName = pheiSource->TabString();
				ehpParms.wsSourceName = wsName;
				const CSecureWString swsBad = _DEC_WS_8A350921____________;
				for ( auto &wcThis : wsName ) {
					if ( wcThis < L' ' || swsBad.find( wcThis ) != std::wstring::npos ) { wcThis = L'_'; }
				}
				if ( wsName.empty() ) { wsName = _DEC_WS_EDC13103_Memory; }
				pDefault = std::filesystem::path( wsName );
			}
			if ( !pDefault.has_parent_path() && m_pmhMemHack ) {
				const std::wstring wsLastDir = m_pmhMemHack->Options().heHexEditorOptions.wsLastOpenFileDirectory;
				if ( wsLastDir.size() ) { pDefault = std::filesystem::path( wsLastDir ) / pDefault; }
			}
			pDefault.replace_extension( std::filesystem::path( static_cast<const std::wstring &>(mx::CStringDecoder::DecodeToWString( petTypes[ehpParms.ui32Type].pcExt, petTypes[ehpParms.ui32Type].sExtLen )) ) );
			ehpParms.wsPath = pDefault.wstring();

			if ( TRUE != CExportHexLayout::CreateExportHexDialog( this, ehpParms ) ) { return; }
			m_ehpLastExport = ehpParms;
			m_ehpLastExport.wsPath.clear();

			const std::filesystem::path pDst( ehpParms.wsPath );
			if ( IsOpenInTab( pDst, SIZE_MAX ) ) {
				lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_88F67A0C_That_file_is_open_in_the_Hex_Editor___Close_it_first_.c_str() );
				return;
			}

			// What to export.
			const MX_COPY_AS caFmt = petTypes[ehpParms.ui32Type].caFormat;
			CCopyFormatter::MX_COPY_SOURCE csSource;
			csSource.fRead = [pheiSource]( uint64_t _ui64Addr, std::vector<uint8_t> &_vDst, size_t _sSize ) {
				return pheiSource->Read( _ui64Addr, _vDst, _sSize );
			};
			csSource.ui64Size = pheiSource->Size();
			csSource.ui32BytesPerRow = ehpParms.ui32BytesPerRow;
			if ( ehpParms.bSelection && phecControl->HasSelection() ) {
				csSource.sSelection = phecControl->Selection();
				// A column selection's lines are rows of the view.
				if ( csSource.sSelection.smMode != MX_SM_NORMAL ) { csSource.ui32BytesPerRow = phecControl->BytesPerRow(); }
			}
			else {
				if ( !csSource.ui64Size ) { return; }
				csSource.sSelection.bHas = true;
				csSource.sSelection.smMode = MX_SM_NORMAL;
				csSource.sSelection.sn.ui64Start = 0;
				csSource.sSelection.sn.ui64End = csSource.ui64Size - 1;
			}
			csSource.caCopyAs = phecControl->CopyParms( caFmt );
			csSource.caCopyAs.wsName = std::filesystem::path( ehpParms.wsSourceName ).filename().wstring();
			csSource.caCopyAs.bByteTextSpaces = ehpParms.bSpaces;
			csSource.caCopyAs.bByteTextLineFeeds = ehpParms.bLineFeeds;
			if ( CExportHexLayout::IsRecordFormat( caFmt ) ) {
				csSource.caCopyAs.bWordAddresses = ehpParms.bWords;
				// The first exported byte is at 0, at its own (displayed) address, or at the custom address.  Addresses wrap like
				//	the records' own address arithmetic.
				const uint64_t ui64First = CCopyFormatter::TotalRanges( csSource ) ? CCopyFormatter::RangeAt( csSource, 0 ).ui64Start : 0;
				switch ( ehpParms.smStart ) {
					case CExportHexLayout::MX_SM_ZERO : { csSource.caCopyAs.caAddress.ui64Bias = 0 - ui64First; break; }
					case CExportHexLayout::MX_SM_CUSTOM : { csSource.caCopyAs.caAddress.ui64Bias = ehpParms.ui64CustomStart - ui64First; break; }
					default : { csSource.caCopyAs.caAddress.ui64Bias = phecControl->StartingAddress(); }
				}
			}

			// Written to a temporary file that then replaces the destination.
			class CHandleSink : public CCopySink {
			public :
				CHandleSink( HANDLE _hFile, DWORD &_dwError ) : m_hFile( _hFile ), m_dwError( _dwError ) {}
				virtual bool											Write( const void * _pvData, size_t _sSize ) override {
					if ( !CLargeCoWFileWindow::WriteAll( m_hFile, _pvData, _sSize, m_dwError ) ) { return false; }
					m_sSize += _sSize;
					return true;
				}
				virtual size_t											Size() const override { return m_sSize; }
			protected :
				HANDLE													m_hFile;
				DWORD &													m_dwError;
				size_t													m_sSize = 0;
			};
			CSecureWString swsMsg;
			DWORD dwError = ERROR_SUCCESS;
			auto fWrite = [&]( HANDLE _hFile, DWORD &_dwErr ) -> bool {
				CHandleSink hsSink( _hFile, _dwErr );
				if ( !CCopyFormatter::RenderFile( csSource, hsSink, swsMsg ) ) {
					if ( _dwErr == ERROR_SUCCESS ) { _dwErr = ERROR_READ_FAULT; }
					return false;
				}
				return true;
			};
			HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			const bool bWritten = CLargeCoWFileWindow::WriteThenReplace( pDst, fWrite, dwError );
			::SetCursor( hOld );
			if ( !bWritten ) {
				FileError( _DEC_WS_9F15717B_Failed_to_export_the_file_, pDst, dwError );
				return;
			}
			if ( m_pmhMemHack && pDst.has_parent_path() ) {
				auto oOptions = m_pmhMemHack->Options();
				oOptions.heHexEditorOptions.wsLastOpenFileDirectory = pDst.parent_path().generic_wstring();
				m_pmhMemHack->SetOptions( oOptions );
			}
			SetStatusBarText( (_DEC_WS_1695187A_Exported__ + pDst.generic_wstring()).c_str(), false );
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Asks for a file of hex text (or Intel HEX, Motorola, Base64, etc.), converts it to bytes, and opens the bytes as a new file.
	 **/
	void CDeusHexMachinaWindow::ImportHex() {
		try {
			// The file.
			OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
			CSecureWString szFileName;
			szFileName.resize( 0xFFFF + 2 );
			CSecureWString wsFilter = _DEC_WS_F4F6D09A_All_Supported_Types_0__txt___c___cpp___h___java___py___hex___ihx___s19___s28___s37___srec___mot___b64___uue___uu_0Hex_Text____txt__0__txt_0Decimal_Text____txt__0__txt_0Binary_Text____txt__0__txt_0Source_Code____c___cpp___h___java___py__0__c___cpp___h___java___py_0Intel_Hex____hex___ihx__0__hex___ihx_0Motorola_S_Records____s19___s28___s37___srec___mot__0__s19___s28___s37___srec___mot_0Base64____b64__0__b64_0Uuencoding____uue___uu__0__uue___uu_0All_Files_______0____0_0;
			CSecureWString swsTitle = _DEC_WS_2FF0701C_Import_Hex;
			std::wstring wsDir;
			if ( m_pmhMemHack ) { wsDir = m_pmhMemHack->Options().heHexEditorOptions.wsLastOpenFileDirectory; }
			ofnOpenFile.hwndOwner = Wnd();
			ofnOpenFile.lpstrFilter = wsFilter.c_str();
			ofnOpenFile.nFilterIndex = m_dwLastImportFilter;
			ofnOpenFile.lpstrFile = szFileName.data();
			ofnOpenFile.nMaxFile = DWORD( szFileName.size() );
			ofnOpenFile.lpstrTitle = swsTitle.c_str();
			ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
			ofnOpenFile.lpstrInitialDir = wsDir.size() ? wsDir.c_str() : nullptr;
			if ( !::GetOpenFileNameW( &ofnOpenFile ) ) { return; }
			m_dwLastImportFilter = ofnOpenFile.nFilterIndex;
			const std::filesystem::path pPath( ofnOpenFile.lpstrFile );

			// The filter chosen decides the kind of text (the first and last filters decide from the contents).
			static const CHexImport::MX_IMPORT_TYPE itTypes[] = {
				CHexImport::MX_IT_AUTO,
				CHexImport::MX_IT_AUTO,
				CHexImport::MX_IT_HEX_TEXT,
				CHexImport::MX_IT_DECIMAL_TEXT,
				CHexImport::MX_IT_BINARY_TEXT,
				CHexImport::MX_IT_SOURCE_CODE,
				CHexImport::MX_IT_INTEL_HEX,
				CHexImport::MX_IT_MOTOROLA,
				CHexImport::MX_IT_BASE64,
				CHexImport::MX_IT_UUENCODING,
			};
			const CHexImport::MX_IMPORT_TYPE itType = ofnOpenFile.nFilterIndex < std::size( itTypes ) ? itTypes[ofnOpenFile.nFilterIndex] : CHexImport::MX_IT_AUTO;

			// Read it all (text files of more than 1 gigabyte are not imported).
			std::vector<uint8_t> vText;
			{
				HANDLE hFile = ::CreateFileW( pPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
				if ( hFile == INVALID_HANDLE_VALUE ) {
					FileError( _DEC_WS_43CE34EC_Failed_to_read_the_file_, pPath, ::GetLastError() );
					return;
				}
				LARGE_INTEGER liSize {};
				bool bOk = ::GetFileSizeEx( hFile, &liSize ) != FALSE;
				DWORD dwError = bOk ? ERROR_SUCCESS : ::GetLastError();
				if ( bOk && uint64_t( liSize.QuadPart ) > 1024ULL * 1024ULL * 1024ULL ) {
					bOk = false;
					dwError = ERROR_FILE_TOO_LARGE;
				}
				if ( bOk ) {
					vText.resize( size_t( liSize.QuadPart ) );
					size_t sDone = 0;
					while ( bOk && sDone < vText.size() ) {
						DWORD dwRead = 0;
						const DWORD dwThis = DWORD( std::min<size_t>( vText.size() - sDone, 16 * 1024 * 1024 ) );
						if ( !::ReadFile( hFile, vText.data() + sDone, dwThis, &dwRead, nullptr ) || !dwRead ) {
							bOk = false;
							dwError = ::GetLastError();
						}
						sDone += dwRead;
					}
				}
				::CloseHandle( hFile );
				if ( !bOk ) {
					FileError( _DEC_WS_43CE34EC_Failed_to_read_the_file_, pPath, dwError );
					return;
				}
			}

			CHexImport::MX_IMPORT_OPTIONS ioOptions;
			CHexImport::MX_IMPORT_RESULT irResult;
			CSecureWString swsError;
			HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			const bool bImported = CHexImport::Import( vText.data(), vText.size(), itType, ioOptions, irResult, swsError );
			::SetCursor( hOld );
			vText = std::vector<uint8_t>();
			if ( !bImported ) {
				lsw::CBase::MessageBoxError( Wnd(), (swsError + _DEC_WS_2BB8AB61__r_n_r_n + pPath.generic_wstring()).c_str(), swsTitle.c_str() );
				return;
			}

			// A new file named after the one imported.
			std::wstring wsName = pPath.stem().wstring();
			wsName += _DEC_WS_34CF84EE__bin;
			std::shared_ptr<CHexEditorInterface> spInterface;
			{
				std::unique_ptr<CHexEditorFile> upIfc( new( std::nothrow ) CHexEditorFile() );
				if ( !upIfc || !upIfc->CreateNew( wsName, irResult.vData ) ) {
					SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true );
					return;
				}
				spInterface = std::shared_ptr<CHexEditorInterface>( upIfc.release() );
			}
			if ( !AddTab( spInterface ) ) { return; }
			// Intel HEX and Motorola files whose leading blank area was skipped start at their first data byte.
			auto phecControl = CurrentEditor();
			if ( phecControl ) {
				phecControl->SetViewType( CHexEditorControl::MX_EA_HEX );
				if ( irResult.ui64StartAddress ) { phecControl->SetStartingAddress( irResult.ui64StartAddress ); }
				UpdateStatusBar_ViewType();
				UpdateStatusBar_PosValue_StartSize();
			}
			if ( m_pmhMemHack && pPath.has_parent_path() ) {
				auto oOptions = m_pmhMemHack->Options();
				oOptions.heHexEditorOptions.wsLastOpenFileDirectory = pPath.parent_path().generic_wstring();
				m_pmhMemHack->SetOptions( oOptions );
			}
			SetStatusBarText( (_DEC_WS_EAFEFFCA_Imported__ + pPath.generic_wstring()).c_str(), false );
		}
		catch ( ... ) { SetStatusBarText( _DEC_WS_F39F91A5_Out_of_memory_.c_str(), true ); }
	}

	/**
	 * Shows the Change Font dialog and applies the font chosen to the Hex Editor (all tabs share it).
	 **/
	void CDeusHexMachinaWindow::ShowChangeFont() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		CHexEditorControl::MX_FONT_SET * pfsSet = phecControl->Font();
		if ( !pfsSet ) { return; }

		CFontDialogLayout::MX_FONT_DIALOG_PARMS fdpParms;
		fdpParms.lfFont = pfsSet->lfFontParms;
		fdpParms.i32PointSize = pfsSet->i32PointSize;
		fdpParms.ui32Dpi = m_wDpiY ? m_wDpiY : USER_DEFAULT_SCREEN_DPI;
		if ( TRUE != CFontDialogLayout::CreateFontDialog( this, fdpParms ) ) { return; }

		if ( !pfsSet->fFont.CreateFontIndirectW( &fdpParms.lfFont ) ) {
			lsw::CBase::MessageBoxError( Wnd(), _DEC_WS_1468A1DF_Internal_error_.c_str(), _DEC_WS_EE6F169E_Change_Font.c_str() );
			return;
		}
		pfsSet->lfFontParms = fdpParms.lfFont;
		pfsSet->i32PointSize = fdpParms.i32PointSize;
		CHexEditorControl::ComputeFontMetrics( (*pfsSet), WORD( fdpParms.ui32Dpi ), Wnd() );
		phecControl->RecalcAndInvalidate();
		RecalcAllBut( phecControl );
	}

	/**
	 * Gets the path of the file whose properties are shown for a tab: the file, or the executable of the process.
	 *
	 * \param _sIdx The tab.
	 * \param _pPath Receives the path.
	 * \return Returns true if the tab has such a file.
	 **/
	bool CDeusHexMachinaWindow::PropertiesPath( size_t _sIdx, std::filesystem::path &_pPath ) {
		if ( _sIdx >= m_vTabs.size() || !m_vTabs[_sIdx].pheiInterface ) { return false; }
		try {
			switch ( m_vTabs[_sIdx].pheiInterface->Type() ) {
				case CHexEditorInterface::MX_HET_FILE : {
					const CHexEditorFile * phefFile = static_cast<const CHexEditorFile *>(m_vTabs[_sIdx].pheiInterface.get());
					if ( phefFile->IsUntitled() ) { return false; }
					_pPath = phefFile->Path();
					break;
				}
				case CHexEditorInterface::MX_HET_PROCESS : {
					_pPath = static_cast<const CHexEditorProcess *>(m_vTabs[_sIdx].pheiInterface.get())->Process().QueryProcessImageName( 0 );
					break;
				}
				case CHexEditorInterface::MX_HET_CUR_PROCESS : {
					_pPath = static_cast<const CHexEditorCurProcess *>(m_vTabs[_sIdx].pheiInterface.get())->Process().QueryProcessImageName( 0 );
					break;
				}
				default : { return false; }
			}
			return !_pPath.empty();
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Shows the Windows Properties dialog of the current file (or of the executable of the current process).
	 **/
	void CDeusHexMachinaWindow::ShowProperties() {
		try {
			std::filesystem::path pPath;
			if ( !PropertiesPath( CurrentTab(), pPath ) ) { return; }
			const CSecureWString swsVerb = _DEC_WS_87C331C7_properties;
			SHELLEXECUTEINFOW seiInfo = { sizeof( seiInfo ) };
			seiInfo.fMask = SEE_MASK_INVOKEIDLIST;
			seiInfo.hwnd = Wnd();
			seiInfo.lpVerb = swsVerb.c_str();
			seiInfo.lpFile = pPath.c_str();
			seiInfo.nShow = SW_SHOWNORMAL;
			if ( !::ShellExecuteExW( &seiInfo ) ) {
				FileError( _DEC_WS_2128232B_Failed_to_show_the_properties_of_the_file_, pPath, ::GetLastError() );
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Turns Read Only mode on or off for the current tab (not available if the data source itself cannot be written).
	 **/
	void CDeusHexMachinaWindow::ToggleReadOnly() {
		const size_t sIdx = CurrentTab();
		if ( sIdx == SIZE_MAX || !m_vTabs[sIdx].pheiInterface || m_vTabs[sIdx].pheiInterface->SourceReadOnly() ) { return; }
		// Anything being typed is finished (or abandoned) first.
		if ( m_vTabs[sIdx].phecWidget ) {
			m_vTabs[sIdx].phecWidget->CancelEdit();
			m_vTabs[sIdx].phecWidget->FlushRealTimeUndo();
		}
		m_vTabs[sIdx].pheiInterface->SetReadOnlyMode( !m_vTabs[sIdx].pheiInterface->ReadOnlyMode() );
		UpdateTabText( sIdx );
		UpdateStatusBar_InsertOverwrite();
		UpdateToolBar();
		if ( m_vTabs[sIdx].phecWidget ) { ::InvalidateRect( m_vTabs[sIdx].phecWidget->Wnd(), nullptr, FALSE ); }
	}

	/**
	 * Turns Keep File Time on or off for the current file.
	 **/
	void CDeusHexMachinaWindow::ToggleKeepFileTime() {
		CHexEditorFile * phefFile = CurrentFile();
		if ( !phefFile || phefFile->IsUntitled() ) { return; }
		phefFile->SetKeepFileTime( !phefFile->KeepFileTime() );
	}

	// Shows the Go To dialog.
	void CDeusHexMachinaWindow::ShowGoTo( uint64_t _ui64DefaultAddress ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
		ndpParms.swsHeaderText = _DEC_WS_3CAE39A1_Go_To___;
		ndpParms.swsLabelText = _DEC_WS_3A737A93_Go_to_Address_;
		ndpParms.bHexInput = phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_HEX ||
			phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_SHORT_HEX;
		ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::GoTo_Verify;
		ndpParms.pvVerifyParm = this;

		{
			auto oOptions = m_pmhMemHack->Options();
			for ( size_t I = 0; I < oOptions.heHexEditorOptions.vGoToHistory.size(); ++I ) {
				ndpParms.vComboItems.push_back( CUtilities::MX_COMBO_ENTRY{ .pwcName = oOptions.heHexEditorOptions.vGoToHistory[I].c_str(), .lpParm = LPARAM( I ) } );
			}
		}

		if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
			uint64_t ui64Target = 0;
			bool bRelative = false;
			int64_t i64Delta = 0;
			CSecureWString swsError;
			phecControl = CurrentEditor();
			if ( !phecControl || !GoToTarget( ndpParms.swsExpression, ndpParms.rResult, ui64Target, bRelative, i64Delta, swsError ) ) {
				if ( swsError.size() ) { SetStatusBarText( swsError.c_str(), true ); }
				return;
			}
			phecControl->SetCaretAddr( ui64Target );
			phecControl->EnsureVisible( ui64Target );
			UpdateStatusBar_PosValue_StartSize();
			m_bHaveGoTo = true;
			m_bGoToRelative = bRelative;
			m_i64GoToDelta = i64Delta;
			m_ui64GoToShown = ui64Target + phecControl->StartingAddress();
			if ( m_pmhMemHack ) {
				auto oOptions = m_pmhMemHack->Options();
				CUtilities::AddOrMove( oOptions.heHexEditorOptions.vGoToHistory, ndpParms.swsExpression );
				m_pmhMemHack->SetOptions( oOptions );
			}
		}
	}

	// Shows the Set Line SPacing dialog.
	void CDeusHexMachinaWindow::ShowSetLineSpacing() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
		ndpParms.swsHeaderText = _DEC_WS_BC168EB1_Default_Hex_Line_Spacing;
		ndpParms.swsLabelText = _DEC_WS_C8FB637C_Enter_the_extra_spacing_between_each_row_of_the_editor_in_pixels_;
		ndpParms.bHexInput = false;
		{
			auto oOptions = m_pmhMemHack->Options();
			for ( size_t I = 0; I < oOptions.heHexEditorOptions.vLineSpacingHistory.size(); ++I ) {
				ndpParms.vComboItems.push_back( CUtilities::MX_COMBO_ENTRY{ .pwcName = oOptions.heHexEditorOptions.vLineSpacingHistory[I].c_str(), .lpParm = LPARAM( I ) } );
			}
		}
		ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::ConstantRange_Verify<std::numeric_limits<uint16_t>::max()>;
		ndpParms.pvVerifyParm = this;
		if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
			phecControl->SetHexLineSpacing( uint16_t( ndpParms.rResult.u.ui64Val ) );
			RecalcAllBut( phecControl );
			if ( m_pmhMemHack ) {
				auto oOptions = m_pmhMemHack->Options();
				CUtilities::AddOrMove( oOptions.heHexEditorOptions.vLineSpacingHistory, ndpParms.swsExpression );
				m_pmhMemHack->SetOptions( oOptions );
			}
		}
	}

	// Shows the Set Custom Line Width dialog.
	void CDeusHexMachinaWindow::ShowSetCustomLineWidth() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
		ndpParms.swsHeaderText = _DEC_WS_6C93F6AE_Custom_Width;
		ndpParms.swsLabelText = _DEC_WS_9A033140_Enter_the_number_of_bytes_per_row_;
		ndpParms.bHexInput = false;
		{
			auto oOptions = m_pmhMemHack->Options();
			for ( size_t I = 0; I < oOptions.heHexEditorOptions.vLineWidthHistory.size(); ++I ) {
				ndpParms.vComboItems.push_back( CUtilities::MX_COMBO_ENTRY{ .pwcName = oOptions.heHexEditorOptions.vLineWidthHistory[I].c_str(), .lpParm = LPARAM( I ) } );
			}
		}
		ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::ConstantRange_Verify<std::numeric_limits<uint32_t>::max()>;
		ndpParms.pvVerifyParm = this;
		if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
			phecControl->SetLineWidth( uint32_t( ndpParms.rResult.u.ui64Val ) );
			RecalcAllBut( phecControl );
			if ( m_pmhMemHack ) {
				auto oOptions = m_pmhMemHack->Options();
				CUtilities::AddOrMove( oOptions.heHexEditorOptions.vLineWidthHistory, ndpParms.swsExpression );
				m_pmhMemHack->SetOptions( oOptions );
			}
		}
	}

	// Shows the Set Group Width dialog.
	void CDeusHexMachinaWindow::ShowSetGroupWidth() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
		ndpParms.swsHeaderText = _DEC_WS_0FF4D032_Custom_Group_By;
		ndpParms.swsLabelText = _DEC_WS_2375A567_Enter_the_number_of_bytes_by_which_to_group_;
		ndpParms.bHexInput = false;
		{
			auto oOptions = m_pmhMemHack->Options();
			for ( size_t I = 0; I < oOptions.heHexEditorOptions.vGroupWidthHistory.size(); ++I ) {
				ndpParms.vComboItems.push_back( CUtilities::MX_COMBO_ENTRY{ .pwcName = oOptions.heHexEditorOptions.vGroupWidthHistory[I].c_str(), .lpParm = LPARAM( I ) } );
			}
		}
		ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::ConstantRange_Verify<std::numeric_limits<uint32_t>::max()>;
		ndpParms.pvVerifyParm = this;
		if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
			phecControl->SetGroupSize( uint32_t( ndpParms.rResult.u.ui64Val ) );
			RecalcAllBut( phecControl );
			if ( m_pmhMemHack ) {
				auto oOptions = m_pmhMemHack->Options();
				CUtilities::AddOrMove( oOptions.heHexEditorOptions.vGroupWidthHistory, ndpParms.swsExpression );
				m_pmhMemHack->SetOptions( oOptions );
			}
		}
	}

	// Shows the Set Division Lines dialog.
	void CDeusHexMachinaWindow::ShowSetDivisionLines() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
		ndpParms.swsHeaderText = _DEC_WS_7F6D8973_Custom_Division_Lines;
		ndpParms.swsLabelText = _DEC_WS_2B021194_Enter_the_number_of_bytes_between_division_lines_;
		ndpParms.bHexInput = false;
		{
			auto oOptions = m_pmhMemHack->Options();
			for ( size_t I = 0; I < oOptions.heHexEditorOptions.vDivisionLinesHistory.size(); ++I ) {
				ndpParms.vComboItems.push_back( CUtilities::MX_COMBO_ENTRY{ .pwcName = oOptions.heHexEditorOptions.vDivisionLinesHistory[I].c_str(), .lpParm = LPARAM( I ) } );
			}
		}
		ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::ConstantRange_Verify<std::numeric_limits<uint64_t>::max()>;
		ndpParms.pvVerifyParm = this;
		if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
			phecControl->SetDivionLines( uint64_t( ndpParms.rResult.u.ui64Val ) );
			RecalcAllBut( phecControl );
			if ( m_pmhMemHack ) {
				auto oOptions = m_pmhMemHack->Options();
				CUtilities::AddOrMove( oOptions.heHexEditorOptions.vDivisionLinesHistory, ndpParms.swsExpression );
				m_pmhMemHack->SetOptions( oOptions );
			}
		}
	}

	/**
	 * Shows the dialog that sets the address at which division lines start (View -> Division Lines -> Set Starting Division
	 *	Offset).
	 **/
	void CDeusHexMachinaWindow::ShowSetDivisionOffset() {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }

		CNumberInputLayout::MX_NUMBER_DIALOG_PARMS ndpParms;
		ndpParms.swsHeaderText = _DEC_WS_52616C30_Starting_Division_Offset;
		ndpParms.swsLabelText = _DEC_WS_56F228E5_Enter_the_address_at_which_division_lines_start__no_lines_are_drawn_before_it__;
		ndpParms.bHexInput = true;
		{
			std::wstring wsDefault;
			CUtilities::ToHex( phecControl->GetDivisionOffset() + phecControl->StartingAddress(), wsDefault, 1, false );
			ndpParms.swsDefaultText = CSecureWString( wsDefault );
		}
		if ( m_pmhMemHack ) {
			const auto & oOptions = m_pmhMemHack->Options();
			for ( size_t I = 0; I < oOptions.heHexEditorOptions.vDivisionOffsetHistory.size(); ++I ) {
				ndpParms.vComboItems.push_back( CUtilities::MX_COMBO_ENTRY{ .pwcName = oOptions.heHexEditorOptions.vDivisionOffsetHistory[I].c_str(), .lpParm = LPARAM( I ) } );
			}
		}
		ndpParms.pfVerifyFunc = &CDeusHexMachinaWindow::ConstantRange_Verify<std::numeric_limits<uint64_t>::max()>;
		ndpParms.pvVerifyParm = this;
		if ( TRUE == CNumberInputLayout::CreateNumberInputDialog( this, ndpParms ) ) {
			const uint64_t ui64Value = uint64_t( ndpParms.rResult.u.ui64Val );
			const uint64_t ui64Bias = phecControl->StartingAddress();
			const uint64_t ui64Offset = (ui64Value >= ui64Bias) ? (ui64Value - ui64Bias) : 0;
			phecControl->SetDivisionOffset( ui64Offset );
			RecalcAllBut( phecControl );
			if ( m_pmhMemHack ) {
				MX_OPTIONS oOptions = m_pmhMemHack->Options();
				CUtilities::AddOrMove( oOptions.heHexEditorOptions.vDivisionOffsetHistory, ndpParms.swsExpression );
				m_pmhMemHack->SetOptions( oOptions );
			}
		}
	}

	/**
	 * Sets the byte order of the current tab (View -> Endian) and updates everything that shows values.
	 *
	 * \param _bBigEndian If true, the tab becomes big-endian.
	 **/
	void CDeusHexMachinaWindow::SetEndian( bool _bBigEndian ) {
		auto phecControl = CurrentEditor();
		if ( !phecControl ) { return; }
		phecControl->SetBigEndian( _bBigEndian );
		UpdateStatusBar_Endian();
		if ( m_piInspector ) { m_piInspector->Refresh(); }
	}

	/**
	 * Changes one of the status-bar formats (View -> Status Bar) and updates the status bar.
	 *
	 * \param _pui32Field The field of the Hex Editor options to change.
	 * \param _ui32Fmt The new format.
	 **/
	void CDeusHexMachinaWindow::SetStatusFormat( uint32_t MX_OPTIONS::MX_HEX_EDITOR::* _pui32Field, uint32_t _ui32Fmt ) {
		if ( !m_pmhMemHack ) { return; }
		try {
			MX_OPTIONS oOptions = m_pmhMemHack->Options();
			oOptions.heHexEditorOptions.*_pui32Field = _ui32Fmt;
			m_pmhMemHack->SetOptions( oOptions );
		}
		catch ( ... ) { return; }
		UpdateStatusBar_Size();
		UpdateStatusBar_PosValue_StartSize();
	}

	/**
	 * Formats a position, size, or selection size for the status bar.
	 *
	 * \param _ui64Value The address or number of bytes.
	 * \param _ui32Fmt The format (an MX_STATUS_FMT value).
	 * \param _bCount If true, _ui64Value is a number of bytes (lines and shorts are rounded up); otherwise it is an address
	 *	(lines are counted from 1).
	 * \param _bCommas If true, decimal numbers have commas between groups of 3 digits.
	 * \param _ui32Bpr The number of bytes per row (for lines).
	 * \return Returns the text.
	 **/
	CSecureWString CDeusHexMachinaWindow::StatusNumber( uint64_t _ui64Value, uint32_t _ui32Fmt, bool _bCount, bool _bCommas, uint32_t _ui32Bpr ) {
		CSecureWString swsRet;
		try {
			uint64_t ui64Val = _ui64Value;
			switch ( _ui32Fmt ) {
				case MX_SBF_LINE_DEC : {
					const uint64_t ui64Bpr = std::max<uint32_t>( _ui32Bpr, 1 );
					ui64Val = _bCount ? (ui64Val / ui64Bpr + ((ui64Val % ui64Bpr) ? 1 : 0)) : (ui64Val / ui64Bpr + 1);
					break;
				}
				case MX_SBF_SHORT_HEX : {}		MX_FALLTHROUGH
				case MX_SBF_SHORT_DEC : {
					ui64Val = _bCount ? ((ui64Val >> 1) + (ui64Val & 1)) : (ui64Val >> 1);
					break;
				}
			}
			std::wstring wsHex;
			switch ( _ui32Fmt ) {
				case MX_SBF_BYTE_HEX : {}		MX_FALLTHROUGH
				case MX_SBF_SHORT_HEX : {
					CUtilities::ToHex( ui64Val, wsHex, 1 );
					swsRet = CSecureWString( wsHex );
					break;
				}
				case MX_SBF_BYTE_OCT : {
					CUtilities::ToOct( ui64Val, wsHex, 1 );
					swsRet = CSecureWString( wsHex );
					break;
				}
				case MX_SBF_BYTE_DEC_HEX : {
					AppendDecimal( swsRet, ui64Val, _bCommas );
					swsRet.push_back( L' ' );
					swsRet.push_back( L'[' );
					CUtilities::ToHex( ui64Val, wsHex, 1 );
					swsRet += wsHex;
					swsRet.push_back( L']' );
					break;
				}
				default : {
					AppendDecimal( swsRet, ui64Val, _bCommas );
				}
			}
		}
		catch ( ... ) {}
		return swsRet;
	}

	/**
	 * Appends a number in decimal.
	 *
	 * \param _swsText The text to which to append the number.
	 * \param _ui64Value The number.
	 * \param _bCommas If true, commas are put between groups of 3 digits.
	 **/
	void CDeusHexMachinaWindow::AppendDecimal( CSecureWString &_swsText, uint64_t _ui64Value, bool _bCommas ) {
		const std::wstring wsDigits = std::to_wstring( _ui64Value );
		for ( size_t I = 0; I < wsDigits.size(); ++I ) {
			if ( _bCommas && I && ((wsDigits.size() - I) % 3) == 0 ) { _swsText.push_back( L',' ); }
			_swsText.push_back( wsDigits[I] );
		}
	}


	// Sets a status-bar item’s text and "warning" status.
	void CDeusHexMachinaWindow::SetStatusBarText( const wchar_t * _pwcText, bool _bWarning, size_t _sIdx, bool _bUpdateStore ) {
		auto psbStatus = StatusBar();
		if ( psbStatus ) {
			psbStatus->SetItemTextColors( MX_GetRgbValue( ::GetSysColor( COLOR_WINDOWTEXT ) ), MX_GetRgbValue( ::GetSysColor( COLOR_GRAYTEXT ) ), INT(_sIdx ) );
			psbStatus->SetItemBkColor( MX_GetRgbValue( _bWarning ? ::GetSysColor( COLOR_3DSHADOW ) : ::GetSysColor( COLOR_3DFACE ) ), INT(_sIdx ) );
			if ( _pwcText ) {
				psbStatus->SetTextW( INT( _sIdx ), 0, _pwcText );
			}
		}
		if ( _sIdx == 0 && _bUpdateStore ) {
			if ( _pwcText ) { m_swsLastStatusText = _pwcText; }
			else { m_swsLastStatusText.clear(); }
			m_bLastStatusTextIsWarning = _bWarning;
		}
	}

	// Update the status-bar Insert/Overwrite part.
	void CDeusHexMachinaWindow::UpdateStatusBar_InsertOverwrite() {
		auto psbStatus = StatusBar();
		if ( psbStatus ) {
			// A data source that cannot change size (a process, a read-only file) is always in Overwrite mode.
			const size_t sIdx = CurrentTab();
			const bool bOverwriteOnly = sIdx != SIZE_MAX && m_vTabs[sIdx].pheiInterface && m_vTabs[sIdx].pheiInterface->OverwriteOnly();
			psbStatus->SetTextW( MX_SB_INSERT_OVERWRITE, 0, ((m_bOverwrite || bOverwriteOnly) ? _DEC_WS_ED03D9E5_OVR : _DEC_WS_1C920D98_INS).c_str() );
		}
	}

	/**
	 * Updates the status-bar Clipboard part to show the active clipboard.
	 **/
	void CDeusHexMachinaWindow::UpdateStatusBar_Clipboard() {
		// Paste depends on the active clipboard.
		UpdateToolBar();
		auto psbStatus = StatusBar();
		if ( psbStatus ) {
			const size_t sIdx = CCopyPasteManager::ActiveClipboard();
			if ( sIdx == CCopyPasteManager::WindowsClipboard ) {
				psbStatus->SetTextW( MX_SB_CLIPBOARD, 0, L"\U0001F4CB" );
			}
			else {
				const wchar_t wcText[] = { L'\xD83D', L'\xDCCB', L' ', wchar_t( L'0' + sIdx ), L'\0' };
				psbStatus->SetTextW( MX_SB_CLIPBOARD, 0, wcText );
			}
		}
	}

	// Update the status-bar Little-Endian/Big-Endian part.
	void CDeusHexMachinaWindow::UpdateStatusBar_Endian() {
		auto phecControl = CurrentEditor();
		if ( phecControl ) {
			auto psbStatus = StatusBar();
			if ( psbStatus ) {
				psbStatus->SetTextW( MX_SB_ENDIAN, 0, (phecControl->IsBigEndian() ? _DEC_WS_455CA0C3_BIG : _DEC_WS_CB7CCC17_LIT).c_str() );
			}
		}
	}

	// Update the status-bar Character-Set part.
	void CDeusHexMachinaWindow::UpdateStatusBar_CharSet() {
		auto phecControl = CurrentEditor();
		if ( phecControl ) {
			auto psbStatus = StatusBar();
			if ( psbStatus ) {
				psbStatus->SetTextA( MX_SB_CHAR_SET, 0, phecControl->CharSetStatusBarCode().c_str() );
			}
		}
	}

	// Update the status-bar View Type part.
	void CDeusHexMachinaWindow::UpdateStatusBar_ViewType() {
		auto phecControl = CurrentEditor();
		if ( phecControl ) {
			auto psbStatus = StatusBar();
			if ( psbStatus ) {
				psbStatus->SetTextW( MX_SB_VIEW_TYPE, 0, phecControl->GetViewTypeAsString().c_str() );
			}
		}
	}

	// Update the status-bar Size part.
	void CDeusHexMachinaWindow::UpdateStatusBar_Size() {
		// The size changes with edits, which also change Undo/Redo.
		UpdateToolBar();
		auto phecControl = CurrentEditor();
		if ( phecControl ) {
			auto psbStatus = StatusBar();
			if ( psbStatus ) {
				CSecureWString swsTmp = _DEC_WS_FBA37944_Size__;
				const uint32_t ui32Fmt = m_pmhMemHack ? m_pmhMemHack->Options().heHexEditorOptions.ui32StatusSizeFmt : uint32_t( MX_SBF_BYTE_DEC );
				const bool bCommas = !m_pmhMemHack || m_pmhMemHack->Options().heHexEditorOptions.bStatusSizeCommas;
				swsTmp += StatusNumber( phecControl->Size(), ui32Fmt, true, bCommas, phecControl->BytesPerRow() );
				psbStatus->SetTextW( MX_SB_FILE_SIZE, 0, swsTmp.c_str() );
			}
		}
	}

	// Updates the status-bar selection ranges/current position/value.
	void CDeusHexMachinaWindow::UpdateStatusBar_PosValue_StartSize() {
		MoveCursorBookmarks();
		// Called when the caret, the selection, or the data under the caret changes, which is what Cut/Copy/Undo/Redo depend on.
		UpdateToolBar();
		// The Inspector shows the values at the caret.
		if ( m_piInspector ) { m_piInspector->Refresh(); }
		if ( m_pebEmulatorBar && m_pebEmulatorBar->Mode() == CEmulatorBar::MX_M_EMULATED ) {
			auto phecCaret = CurrentEditor();
			if ( phecCaret ) { m_pebEmulatorBar->SetCaret( phecCaret->GetSelctStartOrCaret() ); }
		}
		try {
			auto phecControl = CurrentEditor();
			if ( phecControl ) {
				auto psbStatus = StatusBar();
				if ( psbStatus ) {
					const MX_OPTIONS::MX_HEX_EDITOR heDefault;
					const MX_OPTIONS::MX_HEX_EDITOR & heOpts = m_pmhMemHack ? m_pmhMemHack->Options().heHexEditorOptions : heDefault;
					const uint32_t ui32Bpr = phecControl->BytesPerRow();
					std::wstring wsTmp, wsTmp2;
					uint64_t ui64Start = phecControl->GetSelctStartOrCaret();
					// A custom starting address is added to the position shown, and OFFSET says so.
					const uint64_t ui64Bias = phecControl->StartingAddress();
					if ( ui64Bias ) { wsTmp = _DEC_WS_6BCDC989_OFFSET_; }
					if ( phecControl->HasSelection() ) {
						wsTmp += _DEC_WS_37B96B54_Start__;
					}
					else {
						wsTmp += _DEC_WS_D504F73B_Pos__;
					}
					uint64_t ui64Mapped = ui64Start;
					{
						const size_t sCurTab = CurrentTab();
						if ( sCurTab < m_vTabs.size() && m_vTabs[sCurTab].pheiInterface ) { m_vTabs[sCurTab].pheiInterface->DisplayAddress( ui64Start, ui64Mapped ); }
					}
					const uint64_t ui64Shown = ui64Mapped + ui64Bias;
					wsTmp += StatusNumber( (heOpts.ui32StatusPosFmt == MX_SBF_LINE_DEC) ? ui64Start : ui64Shown, heOpts.ui32StatusPosFmt, false, false, ui32Bpr ).c_str();
					psbStatus->SetTextW( MX_SB_POSITION_START, 0, wsTmp.c_str() );

					if ( phecControl->HasSelection() ) {
						wsTmp = _DEC_WS_EA6389C2_Sel__;
						wsTmp += StatusNumber( phecControl->GetTotalSelectedBytes(), heOpts.ui32StatusSelFmt, true, false, ui32Bpr ).c_str();
						psbStatus->SetTextW( MX_SB_VALUE_SEL, 0, wsTmp.c_str() );
					}
					else {
						if ( ui64Start >= phecControl->Size() || heOpts.ui32StatusValueFmt == MX_SBV_NONE ) {
							psbStatus->SetTextW( MX_SB_VALUE_SEL, 0, std::wstring().c_str() );
						}
						else {
							wsTmp = _DEC_WS_ADE191E5_Val__;
							std::vector<uint8_t> vReadMe;
							if ( phecControl->Read( ui64Start, vReadMe, 1 ) && vReadMe.size() ) {
								const uint64_t ui64Val = vReadMe[0];
								if ( heOpts.ui32StatusValueFmt != MX_SBV_HEX ) { wsTmp += std::to_wstring( ui64Val ); }
								if ( heOpts.ui32StatusValueFmt == MX_SBV_HEX ) { CUtilities::ToHex( ui64Val, wsTmp, 2 ); }
								else if ( heOpts.ui32StatusValueFmt == MX_SBV_DEC_HEX || heOpts.ui32StatusValueFmt == MX_SBV_DEC_HEX_BIN ) {
									wsTmp.push_back( L' ' );
									wsTmp.push_back( L'[' );
									CUtilities::ToHex( ui64Val, wsTmp, 2 );
									wsTmp.push_back( L']' );
									if ( heOpts.ui32StatusValueFmt == MX_SBV_DEC_HEX_BIN ) {
										wsTmp.push_back( L' ' );
										wsTmp.push_back( L'[' );
										CUtilities::ToBinary( ui64Val, wsTmp, 8 );
										wsTmp.push_back( L']' );
									}
								}
							}
							else {
								wsTmp += _DEC_WS_968230B3_N_A;
							}
							psbStatus->SetTextW( MX_SB_VALUE_SEL, 0, wsTmp.c_str() );
						}
					}
				}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Called when the mouse enters a tab.
	 * 
	 * \param _iIdx The tab the mouse began to hover over.
	 **/
	void CDeusHexMachinaWindow::TabMouseEnterTab( INT _iIdx ) {
		auto ptTab = Tab();
		if ( !ptTab ) { return; }
		size_t sIdx = size_t( _iIdx );
		if ( sIdx >= m_vTabs.size() ) { return; }
		try {
			if ( m_vTabs[sIdx].phecWidget ) {
				SetStatusBarText( m_vTabs[sIdx].phecWidget->StatusString().c_str(), false, 0, false );
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Called when the mouse leaves a tab.
	 * 
	 * \param _iIdx INdex of the tab the mouse left.
	 **/
	void CDeusHexMachinaWindow::TabMouseLeftTab( INT _iIdx ) {
		SetStatusBarText( m_swsLastStatusText.c_str(), m_bLastStatusTextIsWarning, 0 );
	}

	// Called by the main window before the application closes.
	bool CDeusHexMachinaWindow::WillClose() {
		for ( auto I = m_vChildren.size(); I--; ) {
			if ( m_vChildren[I] ) {
				if ( m_vChildren[I]->Id() == CNumberInputLayout::MX_NI_DIALOG ) {
					::EndDialog( m_vChildren[I]->Wnd(), 0 );
					/*m_vChildren[I]->SetParent( nullptr );
					RemoveChild( m_vChildren[I] );*/
					return true;
				}
			}
		}
		return false;
	}

	// Prepares to create the window.  Creates the atom if necessary.
	void CDeusHexMachinaWindow::PrepareWindow() {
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
	 * The WM_INITMENUPOPUP handler.
	 *
	 * \param _hMenu A handle to the drop-down menu or submenu.
	 * \param _wPos The zero-based relative position of the menu item that opens the drop-down menu or submenu.
	 * \param _bIsWindowMenu Indicates whether the drop-down menu is the window menu. If the menu is the window menu, this parameter is TRUE; otherwise, it is FALSE.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CDeusHexMachinaWindow::InitMenuPopup( HMENU _hMenu, WORD /*_wPos*/, BOOL _bIsWindowMenu ) {
		if ( _bIsWindowMenu ) { return LSW_H_CONTINUE; }
		auto ptTab = Tab();
		if ( !ptTab ) { return LSW_H_CONTINUE; }
		size_t sIdx = size_t( ptTab->GetCurSel() );
		auto phecControl = CurrentEditor();
		bool bTabIsOpen = sIdx < m_vTabs.size() && ptTab->GetItemCount() && phecControl;

		UpdateRecentMenu( _hMenu );
		for ( int I = ::GetMenuItemCount( _hMenu ); --I >= 0; ) {
			UINT uiId = ::GetMenuItemID( _hMenu, I );
			switch ( uiId ) {
				case Layout::MX_M_FILE_SAVE : {
					// Not for processes or read-only files.
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (CanSave() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FILE_SAVE_AS : {}									MX_FALLTHROUGH
				case Layout::MX_M_FILE_SAVE_A_COPY : {
					// Files only.  A read-only file can be saved under another name.
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (CurrentFile() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FILE_SAVE_SELECTION : {
					// Files and processes.
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FILE_SAVE_ALL : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (CanSaveAll() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FILE_CLOSE : {}									MX_FALLTHROUGH
				case Layout::MX_M_FILE_CLOSE_ALL : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (bTabIsOpen ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FILE_CLOSE_ALL_EXCEPT : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && m_vTabs.size() > 1) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FILE_COPY_FILE_PATH : {}							MX_FALLTHROUGH
				case Layout::MX_M_FILE_COPY_FILE_NAME : {
					const CHexEditorFile * phefFile = CurrentFile();
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((phefFile && !phefFile->IsUntitled()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FORMAT_UPPERCASE : {}								MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_LOWERCASE : {}								MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_CAPITALIZE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && phecControl->CanWrite() && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FORMAT_DUPLICATE : {
					const bool bOn = bTabIsOpen && phecControl->CanWrite() && !phecControl->HasColumnSelection() && phecControl->Size() &&
						m_vTabs[sIdx].pheiInterface && !m_vTabs[sIdx].pheiInterface->OverwriteOnly();
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (bOn ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FORMAT_MOVE_LINES_UP : {}							MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_MOVE_LINES_DOWN : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && phecControl->CanWrite() && !phecControl->HasColumnSelection() && phecControl->Size()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FORMAT_TABIFY : {}								MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_UNTABIFY : {}								MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_COMMENT_SELECTION : {}						MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_UNCOMMENT_SELECTION : {}					MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_INCREASE_LINE_INDENT : {}					MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_DECREASE_LINE_INDENT : {}					MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_DELETE_LINE : {}							MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_DELETE_BLANK_LINES : {}					MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_DELETE_LEFT_WORD : {}						MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_DELETE_RIGHT_WORD : {}						MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_DELETE_TO_END_OF_LINE : {}					MX_FALLTHROUGH
				case Layout::MX_M_FORMAT_TRIM_TRAILING_WHITESPACE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | MF_GRAYED );
					break;
				}
				case Layout::MX_M_FILE_REVERT_REFRESH : {}							MX_FALLTHROUGH
				case Layout::MX_M_FILE_RENAME_FILE : {}								MX_FALLTHROUGH
				case Layout::MX_M_FILE_DELETE_FILE : {
					// Files that exist on disk (not processes, not new files that were never saved).
					const CHexEditorFile * phefFile = CurrentFile();
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((phefFile && !phefFile->IsUntitled()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}

				case Layout::MX_M_EDIT_UNDO : {
					EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->CanUndo()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_REDO : {
					EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->CanRedo()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_PASTE : {
					EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->CanPaste()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_CLIPBOARD_0 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_1 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_2 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_3 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_4 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_5 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_6 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_7 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_8 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLIPBOARD_9 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (size_t( uiId - Layout::MX_M_EDIT_CLIPBOARD_0 ) == CCopyPasteManager::ActiveClipboard()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_EDIT_REAL_TIME_FILE_EDITING : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( RealTimeFileEditing() ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_EDIT_REAL_TIME_RAM_TEXT_EDITING : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( RealTimeRamTextEditing() ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_EDIT_INSERT_MODE : {
					// Process memory cannot grow, so it is always in Overwrite mode.
					const bool bProcess = phecControl && phecControl->IsProcess();
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( ((!IsOverwriteMode() && !bProcess) ? MFS_CHECKED : MFS_UNCHECKED) | (bProcess ? MFS_GRAYED : MFS_ENABLED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_EDIT_OVERWRITE_MODE : {
					const bool bProcess = phecControl && phecControl->IsProcess();
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (IsOverwriteMode() || bProcess) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_EDIT_CLEAR_ALL_CHANGES : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_CLEAR_CHANGES : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasChanges()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_CUT : {
					// Cut removes bytes, so it also needs a writable data source (as on the toolbar).
					EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection() && phecControl->CanDelete()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_COPY : {}									MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_ : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_HEX : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_DECIMAL : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_BINARY : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_C : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_JAVA : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_PYTHON : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_C_STRING : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_CS_STRING : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_JAVA_STRING : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_JS_STRING : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_PYTHON_STRING : {}					MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_8_BIT_HEX : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_16_BIT_HEX : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_32_BIT_HEX : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_MOTOROLA_S19 : {}					MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_MOTOROLA_S28 : {}					MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_MOTOROLA_S37 : {}					MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_HEX_EDITOR_AREAS : {}				MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_WEB_PAGE : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_RICH_TEXT : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_BASE64 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_UUENCODING : {}						MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_UINT8 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_INT8 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_UINT16 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_INT16 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_UINT32 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_INT32 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_UINT64 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_INT64 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_P16 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_P32 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_P64 : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_FLOAT10 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_FLOAT11 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_BFLOAT : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_FLOAT16 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_FLOAT32 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_FLOAT64 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_PCM8 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_PCM16 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_PCM24 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_COPY_AS_PCM32 : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_DELETE : {
					EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}

				case Layout::MX_M_SELECT_SELECT_ALL : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && !phecControl->IsProcess()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_WORD : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->Size()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_LINE : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->Size()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_REVSERSE_SELECTION : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_MARK_SELECTION_START : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_MARK_SELECTION_END : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_COLUMN_MODE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->SelectionIsColumn()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_SELECT_SELECT_RANGE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (bTabIsOpen ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_EXPAND_SELECTION : {
					// Not available yet.
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | MF_GRAYED );
					break;
				}
				case Layout::MX_M_EDIT_CLEAR_CLICKED_CHANGE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((phecControl && phecControl->HasChanges()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_READ_ONLY : {
					// Checked when edits are refused; only Read Only mode can be turned off (not a read-only file or process).
					const size_t sIdx = CurrentTab();
					const CHexEditorInterface * pheiThis = (sIdx != SIZE_MAX) ? m_vTabs[sIdx].pheiInterface.get() : nullptr;
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( ((pheiThis && pheiThis->ReadOnly()) ? MFS_CHECKED : MFS_UNCHECKED) |
							((pheiThis && !pheiThis->SourceReadOnly()) ? MFS_ENABLED : MFS_GRAYED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_TOOLS_EXPRESSION_EVALUATOR : {
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | (m_peeExpEval ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_TOOLS_INSPECTOR : {
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | (m_piInspector ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_TOOLS_FIND_RESULTS : {
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | (m_pfrwFindResults ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_TOOLS_BOOKMARKS : {
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | (m_pbwBookmarks ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_FIND_REPLACE : {}									MX_FALLTHROUGH
				case Layout::MX_M_FIND_REPLACE_NEXT : {}							MX_FALLTHROUGH
				case Layout::MX_M_FIND_REPLACE_PREV : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && phecControl->CanWrite()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FIND_FIND : {}									MX_FALLTHROUGH
				case Layout::MX_M_FIND_FIND_NEXT : {}								MX_FALLTHROUGH
				case Layout::MX_M_FIND_FIND_PREV : {}								MX_FALLTHROUGH
				case Layout::MX_M_FIND_FIND_STRINGS : {}							MX_FALLTHROUGH
				case Layout::MX_M_FIND_GOTO : {}									MX_FALLTHROUGH
				case Layout::MX_M_FIND_PREV_SECTOR : {}								MX_FALLTHROUGH
				case Layout::MX_M_FIND_NEXT_SECTOR : {}								MX_FALLTHROUGH
				case Layout::MX_M_FIND_ADD_BOOKMARK : {}							MX_FALLTHROUGH
				case Layout::MX_M_FIND_TOGGLE_BOOKMARK : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (bTabIsOpen ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FIND_GOTO_AGAIN : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && m_bHaveGoTo) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FIND_NEXT_BOOKMARK : {}							MX_FALLTHROUGH
				case Layout::MX_M_FIND_PREV_BOOKMARK : {}							MX_FALLTHROUGH
				case Layout::MX_M_FIND_CLEAR_BOOKMARKS : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bTabIsOpen && m_vTabs[sIdx].vBookmarks.size()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_FIND_FIND_IN_FILES : {}							MX_FALLTHROUGH
				case Layout::MX_M_FIND_REPLACE_IN_FILES : {}						MX_FALLTHROUGH
				case Layout::MX_M_FIND_JUMP_TO_TEMPLATE_VARIABLE : {}				MX_FALLTHROUGH
				case Layout::MX_M_FIND_JUMP_TO_MATCHING_BRACE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | MF_GRAYED );
					break;
				}
				case Layout::MX_M_EDIT_PASTE_SPECIAL : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((phecControl && phecControl->CanWrite() && ::CountClipboardFormats() > 0) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_INSERT_FILE : {}								MX_FALLTHROUGH
				case Layout::MX_M_EDIT_INSERT_BYTES : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_SET_FILE_SIZE : {
					// The size of the data changes (not for processes).
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((phecControl && phecControl->CanResize()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_OVERWRITE_FILE : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_OVERWRITE_BYTES : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_INSERT_COLOR : {}							MX_FALLTHROUGH
				case Layout::MX_M_EDIT_INSERT_DATE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((phecControl && phecControl->CanWrite()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_EDIT_KEEP_FILE_TIME : {
					const CHexEditorFile * phefFile = CurrentFile();
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( ((phefFile && phefFile->KeepFileTime()) ? MFS_CHECKED : MFS_UNCHECKED) |
							((phefFile && !phefFile->IsUntitled()) ? MFS_ENABLED : MFS_GRAYED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_EDIT_PROPERTIES : {
					std::filesystem::path pPath;
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (PropertiesPath( CurrentTab(), pPath ) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_VIEW_FONT_CHANGE_FONT : {}						MX_FALLTHROUGH
				case Layout::MX_M_VIEW_ADDRESSES_SET_STARTING_ADDRESS : {}			MX_FALLTHROUGH
				case Layout::MX_M_FILE_EXPORT_HEX : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (bTabIsOpen ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_MOVE_SELECTION_BACK : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_SELECT_MOVE_SELECTION_FORWARD : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->HasSelection()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}

				case Layout::MX_M_VIEW_FONT_ENLARGE_FONT : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->Font()->i32PointSize < 72) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_VIEW_FONT_SHRINK_FONT : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | ((phecControl && phecControl->Font()->i32PointSize > 2) ? MF_ENABLED : MF_GRAYED) );
					break;
				}

				case Layout::MX_M_VIEW_EDIT_AS_TEXT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_TEXT) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_HEX : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_HEX) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_BINARY : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_BINARY) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_SCRIPT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( MFS_GRAYED | ((phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_SCRIPT) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_TEMPLATE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( MFS_GRAYED | ((phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_TEMPLATE) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_EBCDIC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_EBCDIC) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_UNICODE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_UTF16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_UTF8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_UTF8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_PROCESS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_PROCESS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_CODE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_CODE) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EDIT_AS_TAGGED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetViewType() == CHexEditorControl::MX_EA_TAGGED) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_CHAR_SET_ASCII : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_ASCII) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_ASCII_ANSI : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_ASCII_ANSI) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_ASCII_OEM : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_ASCII_OEM) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_EBCDIC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_EBCDIC) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_UNICODE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_UNICODE) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_UTF8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_UTF8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_MACINTOSH : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_MACINTOSH) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_ARABIC_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_ARABIC_WINDOWS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_ARABIC_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_ARABIC_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_BALTIC_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_BALTIC_WINDOWS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_BALTIC_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_BALTIC_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_CHINESE_SIMP : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_CHINESE_SIMPLIFIED) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_CHINESE_TRAD : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_CHINESE_TRADITIONAL) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_CYRILLIC_WINDOWS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_KOI8R : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_CYRILLIC_KOI8_R) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_KOI8U : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_CYRILLIC_KOI8_U) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_CYRILLIC_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_CYRILLIC_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_EASTERN_EUR_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_EASTERN_EUROPE_WINDOWS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_EASTERN_EUR_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_EASTERN_EUROPE_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_GREEK_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_GREEK_WINDOWS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_GREEK_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_GREEK_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_HEBREW_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_HEBREW_WINDOWS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_HEBREW_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_HEBREW_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_JAPANESE_JIS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_JAPANESE_JIS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_JAPANESE_EUC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_JAPANESE_EUC_JP) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_KOREAN : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_KOREAN) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_THAI : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_THAI) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_TURKISH_WINDOWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_TURKISH_WINDWOS) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_TURKISH_ISO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_TURKISH_ISO) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_CHAR_SET_VIETNAMESE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetCharacterSet() == CCharSets::MX_CS_VIETNAMESE) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_ADDRESSES_SHOW_LINE_NUMBERS_ADDRESSES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetShowAddressGutter()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_HEX : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_HEX) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_DEC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_DEC) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_OCT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_BYTES_OCT) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_LINE_DEC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_LINE_NUMBER) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_SHORT_HEX : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_SHORT_HEX) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_SHORT_DEC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAddressGutterFmt() == CHexEditorControl::MX_AF_SHORT_DEC) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_LINE_WIDTH_4_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && phecControl->GetLineWidth() == 4) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_8_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && phecControl->GetLineWidth() == 8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_12_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && phecControl->GetLineWidth() == 12) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_16_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && phecControl->GetLineWidth() == 16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_20_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && phecControl->GetLineWidth() == 20) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_40_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && phecControl->GetLineWidth() == 40) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_AUTO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLineWidthAuto()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_DEFAULT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (phecControl ? MFS_ENABLED : MFS_DISABLED) | ((!phecControl || phecControl->GetUseDefaultLineWidth()) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_FONT_USE_DEFAULT_FONT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (phecControl ? MFS_ENABLED : MFS_DISABLED) | ((!phecControl || phecControl->GetUseDefaultFont()) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_GROUP_BY_SWAP : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( ((phecControl && phecControl->GetGroupSize() > 1) ? MFS_ENABLED : MFS_DISABLED) | ((phecControl && phecControl->GetSwapGroups()) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LINE_WIDTH_CUSTOM : {
					bool bIsKnownSize = phecControl && (phecControl->GetLineWidth() == 4 ||
						phecControl->GetLineWidth() == 8 ||
						phecControl->GetLineWidth() == 12 ||
						phecControl->GetLineWidth() == 16 ||
						phecControl->GetLineWidth() == 20 ||
						phecControl->GetLineWidth() == 40);
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && !phecControl->GetLineWidthAuto() && !bIsKnownSize) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_GROUP_BY_BYTE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetGroupSize() == 1) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_GROUP_BY_SHORT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetGroupSize() == 2) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_GROUP_BY_INT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetGroupSize() == 4) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_GROUP_BY_INT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetGroupSize() == 8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_GROUP_BY_CUSTOM : {
					bool bIsKnownSize = phecControl && (phecControl->GetGroupSize() == 1 ||
						phecControl->GetGroupSize() == 2 ||
						phecControl->GetGroupSize() == 4 ||
						phecControl->GetGroupSize() == 8);
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( !bIsKnownSize ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_DIVISION_LINES_NONE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetDivisionLines() == 0) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_DIVISION_LINES_1_BYTE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetDivisionLines() == 1) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_DIVISION_LINES_2_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetDivisionLines() == 2) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_DIVISION_LINES_4_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetDivisionLines() == 4) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_DIVISION_LINES_8_BYTES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetDivisionLines() == 8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_LEFT_AREA_HEX : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_HEX) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_CHAR : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_CHAR) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_OCTAL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_OCT) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_BINARY : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_BIN) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_DECIMAL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_DEC) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_UINT8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_UINT8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_INT8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_INT8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_UINT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_UINT16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_INT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_INT16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_UINT32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_UINT32) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_INT32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_INT32) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_UINT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_UINT64) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_INT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_INT64) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_POINTER16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_POINTER16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_POINTER32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_POINTER32) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_POINTER64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_POINTER64) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_FLOAT10 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_FLOAT10) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_FLOAT11 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_FLOAT11) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_BFLOAT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_BFLOAT16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_FLOAT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_FLOAT16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_FLOAT32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_FLOAT32) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_FLOAT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_FLOAT64) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_PCM8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_PCM8) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_PCM16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_PCM16) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_PCM24 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_PCM24) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_LEFT_AREA_PCM32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetLeftAreaFormat() == MX_DF_PCM32) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_RIGHT_AREA_HEX : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_HEX && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_CHAR : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_CHAR && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_OCTAL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_OCT && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_BINARY : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_BIN && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_DECIMAL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_DEC && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_UINT8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_UINT8 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_INT8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_INT8 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_UINT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_UINT16 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_INT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_INT16 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_UINT32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_UINT32 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_INT32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_INT32 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_UINT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_UINT64 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_INT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_INT64 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_POINTER16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_POINTER16 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_POINTER32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_POINTER32 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_POINTER64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_POINTER64 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT10 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_FLOAT10 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT11 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_FLOAT11 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_BFLOAT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_BFLOAT16 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_FLOAT16 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_FLOAT32 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_FLOAT64 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_FLOAT64 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_PCM8 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_PCM8 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_PCM16 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_PCM16 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_PCM24 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_PCM24 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_PCM32 : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRightAreaFormat() == MX_DF_PCM32 && !phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RIGHT_AREA_HIDE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->RightAreaHidden()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case Layout::MX_M_VIEW_HIGHLIGHTING_LINEFEED_CHARS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetHighlightingLinefeed()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_ALPHA_CHARS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetHighlightingAlphaNumeric()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_CONTROL_CHARS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetHighlightingControl()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_NON_ASCII : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetHighlightingNonAscii()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_ZEROES : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetHighlightingZeros()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_POINTERS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetHighlightingPointers()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_SEL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAutoHighlightSel()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS_CASE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAutoHighlightCase()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS_WORD : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetAutoHighlightWord()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_DIVISION_LINES_SET_STARTING : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (phecControl ? MFS_ENABLED : MFS_DISABLED) | ((phecControl && phecControl->GetDivisionOffset()) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_HEX : {}				MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_DEC : {}				MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_DEC_HEX : {}			MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_OCT : {}				MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_LINE_DEC : {}				MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_SHORT_HEX : {}			MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_SHORT_DEC : {
					const uint32_t ui32Fmt = m_pmhMemHack ? m_pmhMemHack->Options().heHexEditorOptions.ui32StatusPosFmt : uint32_t( MX_SBF_BYTE_DEC_HEX );
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((uiId - Layout::MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_HEX == ui32Fmt) ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_HEX : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_DEC : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_DEC_HEX : {}	MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_OCT : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_LINE_DEC : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_SHORT_HEX : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_SHORT_DEC : {
					const uint32_t ui32Fmt = m_pmhMemHack ? m_pmhMemHack->Options().heHexEditorOptions.ui32StatusSizeFmt : uint32_t( MX_SBF_BYTE_DEC );
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((uiId - Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_HEX == ui32Fmt) ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_COMMAS : {
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((!m_pmhMemHack || m_pmhMemHack->Options().heHexEditorOptions.bStatusSizeCommas) ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_HEX : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_DEC : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_DEC_HEX : {}	MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_OCT : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_LINE_DEC : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_SHORT_HEX : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_SHORT_DEC : {
					const uint32_t ui32Fmt = m_pmhMemHack ? m_pmhMemHack->Options().heHexEditorOptions.ui32StatusSelFmt : uint32_t( MX_SBF_BYTE_DEC_HEX );
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((uiId - Layout::MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_HEX == ui32Fmt) ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC : {}				MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_HEX : {}				MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC_HEX : {}			MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC_HEX_BIN : {}		MX_FALLTHROUGH
				case Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_NONE : {
					const uint32_t ui32Fmt = m_pmhMemHack ? m_pmhMemHack->Options().heHexEditorOptions.ui32StatusValueFmt : uint32_t( MX_SBV_DEC_HEX );
					::CheckMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((uiId - Layout::MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC == ui32Fmt) ? MF_CHECKED : MF_UNCHECKED) );
					break;
				}
				case Layout::MX_M_VIEW_ENDIAN_LE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE | MIIM_FTYPE, .fType = MFT_RADIOCHECK,
						.fState = UINT( (phecControl ? MFS_ENABLED : MFS_DISABLED) | ((phecControl && !phecControl->IsBigEndian()) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ENDIAN_BE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE | MIIM_FTYPE, .fType = MFT_RADIOCHECK,
						.fState = UINT( (phecControl ? MFS_ENABLED : MFS_DISABLED) | ((phecControl && phecControl->IsBigEndian()) ? MFS_CHECKED : MFS_UNCHECKED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_ENDIAN_TOGGLE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (phecControl ? MF_ENABLED : MF_GRAYED) );
					break;
				}

				case Layout::MX_M_VIEW_RULER_SHOW : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetShowRuler()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RULER_SHOW_LABELS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetShowRulerLabels()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RULER_SHOW_ARROWS : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetShowRulerCaret()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RULER_DISPLAY_FMT_HEX : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRulerFormat() == CHexEditorControl::MX_RF_HEX) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_RULER_DISPLAY_FMT_DEC : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetRulerFormat() == CHexEditorControl::MX_RF_DEC) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_MINI_MAP_SHOW : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( (phecControl && phecControl->GetShowMiniMap()) ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EMULATED_MEMORY : {
					const bool bEmulated = TabIsEmulated( sIdx );
					const bool bProcess = TabProcessId( sIdx ) != 0;
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (bEmulated ? MFS_CHECKED : MFS_UNCHECKED) | ((bEmulated || bProcess) ? MFS_ENABLED : MFS_GRAYED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case Layout::MX_M_VIEW_EMULATOR_REFRESH : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (TabIsEmulated( sIdx ) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case Layout::MX_M_VIEW_MINI_MAP_OPTIONS : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (phecControl ? MF_ENABLED : MF_GRAYED) );
					break;
				}
			}
		}

		return LSW_H_HANDLED;
	}

	// Recalc all but the given control.
	void CDeusHexMachinaWindow::RecalcAllBut( const CHexEditorControl * _phecSkipMe ) {
		for ( size_t I = m_vTabs.size(); I--; ) {
			if ( m_vTabs[I].phecWidget != _phecSkipMe ) {
				m_vTabs[I].phecWidget->RecalcAndInvalidate();
			}
		}
	}

	// Adds a tab.
	bool CDeusHexMachinaWindow::AddTab( const std::shared_ptr<CHexEditorInterface> &_spInterface ) {
		MX_HEX_TAB htTab;
		htTab.pheiInterface = _spInterface;
		try {
			htTab.spColors = std::make_shared<CAddressColors>();
			auto ptTab = Tab();
			if ( ptTab ) {
				CHexEditorControl::PrepareControl();
				

				CSecureString sLeftSizeExp;
				mx::CStringDecoder::Decode( _T_2762F803_____P__VCL, _LEN_2762F803, sLeftSizeExp );
				CSecureString sRightSizeExp;
				mx::CStringDecoder::Decode( _T_DD6DC560_____P__VCR, _LEN_DD6DC560, sRightSizeExp );
				CSecureString sTopSizeExp;
				mx::CStringDecoder::Decode( _T_340E6055_____P__VCT, _LEN_340E6055, sTopSizeExp );
				CSecureString sBottomSizeExp;
				mx::CStringDecoder::Decode( _T_C0DAD504_____P__VCB, _LEN_C0DAD504, sBottomSizeExp );
				LSW_WIDGET_LAYOUT wlLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager())->FixLayout( LSW_WIDGET_LAYOUT{
					MX_HEX_CONTROL,									// ltType
					static_cast<WORD>(Layout::MX_W_TAB_START + ptTab->GetItemCount()),	// wId
					nullptr,										// lpwcClass
					TRUE,											// bEnabled
					TRUE,											// bActive
					0,												// iLeft
					0,												// iTop
					0,												// dwWidth
					0,												// dwHeight
					WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP ,		// dwStyle
					0,												// dwStyleEx
					nullptr,										// pwcText
					0,												// sTextLen
					static_cast<DWORD>(ptTab->Id()),				// dwParentId

					sLeftSizeExp.c_str(), 0,						// pcLeftSizeExp
					sRightSizeExp.c_str(), 0,						// pcRightSizeExp
					sTopSizeExp.c_str(), 0,							// pcTopSizeExp
					sBottomSizeExp.c_str(), 0,						// pcBottomSizeExp
					nullptr, 0,										// pcWidthSizeExp
					nullptr, 0,										// pcHeightSizeExp
				} );
				CHexEditorControl::MX_CREATION_PARMS cpCreation;
				cpCreation.psOptions = m_sOptions;
				cpCreation.pfsFixedRowFont = &m_fsFixedRowFont;
				cpCreation.pfsDynamicRowFont = &m_fsTextViewFont;
				cpCreation.phecFg = &m_hecFgColors;
				cpCreation.phecBg = &m_hecBgColors;
				htTab.phecWidget = static_cast<CHexEditorControl *>(static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager())->CreateWidget( wlLayout, ptTab, TRUE, NULL, reinterpret_cast<uint64_t>(&cpCreation) ));
				if ( !htTab.phecWidget ) {
					//delete tTab.ppoPeObject;
					return false;
				}
				htTab.phecWidget->InitControl( htTab.phecWidget->Wnd() );

				m_vTabs.insert( m_vTabs.begin(), htTab );

				auto swsName = _spInterface->TabString();
				TCITEMW tciItem = { 0 };
				tciItem.mask = TCIF_TEXT;
				tciItem.pszText = const_cast<LPWSTR>(swsName.c_str());

				

				if ( ptTab->InsertItem( 0, &tciItem, htTab.phecWidget ) == -1 ) {
					delete htTab.phecWidget;
					//delete htTab.pheiInterface;
					return false;
				}

				htTab.phecWidget->SetStream( htTab.pheiInterface.get(), this );
				htTab.phecWidget->SetAddressColors( htTab.spColors );
				if ( m_vTabs.size() && m_vTabs[0].pheiInterface == htTab.pheiInterface ) {
					const std::wstring wsPath = BookmarkPath( 0 );
					const std::vector<CBookmarks::MX_BOOKMARK> * pvSaved = (m_pmhMemHack && !wsPath.empty()) ? m_pmhMemHack->UiState().FileBookmarks( wsPath ) : nullptr;
					if ( pvSaved ) {
						const uint64_t ui64Size = htTab.pheiInterface->Size();
						for ( const auto & bThis : (*pvSaved) ) {
							if ( bThis.ui64Start < ui64Size ) { m_vTabs[0].vBookmarks.push_back( bThis ); }
						}
						RefreshBookmarkColors( 0 );
						++m_ui64BookmarksRevision;
					}
				}

				LSW_RECT rInternalSize = ptTab->WindowRect().ScreenToClient( ptTab->Wnd() );
				ptTab->AdjustRect( FALSE, &rInternalSize );
				::MoveWindow( htTab.phecWidget->Wnd(), rInternalSize.left, rInternalSize.top, rInternalSize.Width(), rInternalSize.Height(), TRUE );
				UpdateStatusBar_Endian();
				UpdateStatusBar_CharSet();
				UpdateStatusBar_ViewType();
				UpdateStatusBar_Size();
				UpdateStatusBar_PosValue_StartSize();
				UpdateStatusBar_InsertOverwrite();
				UpdateToolBar();
				return true;
			}
		}
		catch ( ... ) {
			delete htTab.phecWidget;
			//delete htTab.pheiInterface;
		}
		return false;
	}

	// Verification function for the Go To dialog.
	/**
	 * Checks the address entered in the Set Starting Address dialog.
	 *
	 * \param _pvThis The CDeusHexMachinaWindow.
	 * \param _ndpParms The dialog's parameters, holding the result.
	 * \return Returns true if the result is an unsigned integer.
	 **/
	bool CDeusHexMachinaWindow::StartingAddress_Verify( void * /*_pvThis*/, const mx::CNumberInputLayout::MX_NUMBER_DIALOG_PARMS &_ndpParms ) {
		auto rCastResult = ee::CExpEvalContainer::ConvertResult( _ndpParms.rResult, ee::EE_NC_UNSIGNED );
		if ( rCastResult.ncType != ee::EE_NC_UNSIGNED ) {
			auto swsTitle = _DEC_WS_9607671B_Invalid_Expression;
			auto swsError = _DEC_WS_16D063D0_The_given_expression_must_evaluate_to_an_unsigned_integer_;
			lsw::CBase::MessageBoxError( _ndpParms.pwThis->Wnd(), swsError.c_str(), swsTitle.c_str() );
			return false;
		}
		return true;
	}

	bool CDeusHexMachinaWindow::GoTo_Verify( void * _pvThis, const mx::CNumberInputLayout::MX_NUMBER_DIALOG_PARMS &_ndpParms ) {
		auto pdhmwThis = static_cast<CDeusHexMachinaWindow *>(_pvThis);
		if ( !pdhmwThis->CurrentEditor() ) { return true; }
		uint64_t ui64Target = 0;
		bool bRelative = false;
		int64_t i64Delta = 0;
		CSecureWString swsError;
		if ( !pdhmwThis->GoToTarget( _ndpParms.swsExpression, _ndpParms.rResult, ui64Target, bRelative, i64Delta, swsError ) ) {
			auto swsTitle = _DEC_WS_9607671B_Invalid_Expression;
			lsw::CBase::MessageBoxError( _ndpParms.pwThis->Wnd(), swsError.c_str(), swsTitle.c_str() );
			return false;
		}
		return true;
	}

}	// namespace mx
