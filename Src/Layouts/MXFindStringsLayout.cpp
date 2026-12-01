#include "MXFindStringsLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_FS_L														7
#define MX_FS_W														256
#define MX_FS_TARGET_W												170
#define MX_FS_RANGE_L												(MX_FS_L + MX_FS_TARGET_W + 6)
#define MX_FS_RANGE_W												(MX_FS_W - MX_FS_L - MX_FS_RANGE_L)
#define MX_FS_IN_L													(MX_FS_L + MX_GROUP_LEFT + 2)
#define MX_FS_LABEL_W												82
#define MX_FS_CTRL_L												(MX_FS_IN_L + MX_FS_LABEL_W + 2)
#define MX_FS_MIN_W													36
#define MX_FS_TYPE_W												(MX_FS_L + MX_FS_TARGET_W - MX_GROUP_RIGHT - MX_FS_CTRL_L)
#define MX_FS_ROW0_T												(MX_FS_L + MX_GROUP_TOP + 3)
#define MX_FS_ROW1_T												(MX_FS_ROW0_T + 17)
#define MX_FS_TOP_H													(MX_FS_ROW1_T + MX_DEF_COMBO_HEIGHT + MX_GROUP_BOTTOM + 3 - MX_FS_L)
#define MX_FS_ADV_T													(MX_FS_L + MX_FS_TOP_H + 6)
#define MX_FS_TOGGLE_W												10
#define MX_FS_ADV_LABEL_W											60
#define MX_FS_NULL_T												(MX_FS_ADV_T + MX_FS_TOGGLE_W + 6)
#define MX_FS_MATCH_T												(MX_FS_NULL_T + MX_DEF_CHECK_HEIGHT + 6)
#define MX_FS_COL0_L												(MX_FS_L + MX_GROUP_LEFT + 2)
#define MX_FS_COL_W													((MX_FS_W - MX_FS_L * 2 - MX_GROUP_LEFT * 2 - 4) / 2)
#define MX_FS_COL1_L												(MX_FS_COL0_L + MX_FS_COL_W + 4)
#define MX_FS_CUSTOM_W												(MX_FS_COL_W - 4)
#define MX_FS_MATCH_ROW( ROW )										(MX_FS_MATCH_T + MX_GROUP_TOP + 2 + (ROW) * 13)
#define MX_FS_MATCH_H												(MX_FS_MATCH_ROW( 4 ) + MX_DEF_EDIT_HEIGHT + MX_GROUP_BOTTOM + 3 - MX_FS_MATCH_T)
#define MX_FS_BUTTON_T												(MX_FS_MATCH_T + MX_FS_MATCH_H + 8)
#define MX_FS_H														(MX_FS_BUTTON_T + MX_DEF_BUTTON_HEIGHT + MX_FS_L)

	// == Members.
	// The layout of the Find Strings dialog.
	LSW_WIDGET_LAYOUT CFindStringsLayout::m_wlFindStringsDialog[] = {
		{
			MX_FIND_STRINGS,						// ltType
			MX_FSI_DIALOG,							// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			MX_FS_W,								// dwWidth
			MX_FS_H,								// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,	// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,	// dwStyleEx
			MX_MAKE_WCHAR( _T_5E8E76E8_Find_Strings ),		// pwcText
			_LEN_5E8E76E8,					// sTextLen
			MX_FSI_NONE,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_FSI_TARGET_GROUP,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_L,								// iLeft
			MX_FS_L,								// iTop
			MX_FS_TARGET_W,							// dwWidth
			MX_FS_TOP_H,							// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_3946BB18_Target_String ),	// pwcText
			_LEN_3946BB18,					// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_FSI_MIN_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_IN_L,								// iLeft
			MX_FS_ROW0_T + 2,						// iTop
			MX_FS_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_6CA9A866__Minimum_String_Length_ ),	// pwcText
			_LEN_6CA9A866,			// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_EDIT,							// ltType
			MX_FSI_MIN_EDIT,						// wId
			WC_EDITW,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			MX_FS_CTRL_L,							// iLeft
			MX_FS_ROW0_T,							// iTop
			MX_FS_MIN_W,							// dwWidth
			MX_DEF_EDIT_HEIGHT,						// dwHeight
			MX_EDITSTYLE | ES_NUMBER,				// dwStyle
			WS_EX_CLIENTEDGE,						// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_UPDOWN,							// ltType
			MX_FSI_MIN_UPDOWN,						// wId
			UPDOWN_CLASSW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_CTRL_L + MX_FS_MIN_W,				// iLeft
			MX_FS_ROW0_T,							// iTop
			10,										// dwWidth
			MX_DEF_EDIT_HEIGHT,						// dwHeight
			MX_UPDOWN_STYLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_NOTHOUSANDS,	// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_FSI_TYPE_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_IN_L,								// iLeft
			MX_FS_ROW1_T + 2,						// iTop
			MX_FS_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_16D0E700_String__Type_ ),	// pwcText
			_LEN_16D0E700,					// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_FSI_TYPE_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_CTRL_L,							// iLeft
			MX_FS_ROW1_T,							// iTop
			MX_FS_TYPE_W,							// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE_LIST,						// dwStyle
			MX_COMBOSTYLEEX_LIST,					// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_FSI_RANGE_GROUP,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_RANGE_L,							// iLeft
			MX_FS_L,								// iTop
			MX_FS_RANGE_W,							// dwWidth
			MX_FS_TOP_H,							// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_5246754D_Range ),			// pwcText
			_LEN_5246754D,							// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_RADIO,							// ltType
			MX_FSI_ENTIRE,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_RANGE_L + MX_GROUP_LEFT,			// iLeft
			MX_FS_ROW0_T + 1,						// iTop
			MX_FS_RANGE_W - MX_GROUP_LEFT * 2,		// dwWidth
			MX_DEF_RADIO_HEIGHT,					// dwHeight
			MX_RADIOSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_69E5268D__Entire_File ),		// pwcText
			_LEN_69E5268D,					// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_RADIO,							// ltType
			MX_FSI_SELECTION,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_RANGE_L + MX_GROUP_LEFT,			// iLeft
			MX_FS_ROW1_T + 1,						// iTop
			MX_FS_RANGE_W - MX_GROUP_LEFT * 2,		// dwWidth
			MX_DEF_RADIO_HEIGHT,					// dwHeight
			MX_RADIOSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_5394813B__Selection ),		// pwcText
			_LEN_5394813B,						// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_FSI_ADVANCED_TOGGLE,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_L,								// iLeft
			MX_FS_ADV_T,							// iTop
			MX_FS_TOGGLE_W,							// dwWidth
			MX_FS_TOGGLE_W,							// dwHeight
			MX_BUTTONSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_97DDB3F8__ ),				// pwcText
			_LEN_97DDB3F8,								// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_FSI_ADVANCED_LABEL,					// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_L + MX_FS_TOGGLE_W + 3,			// iLeft
			MX_FS_ADV_T + 1,						// iTop
			MX_FS_ADV_LABEL_W,						// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_20A1D916_Advanced_Options ),	// pwcText
			_LEN_20A1D916,				// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_FSI_ADVANCED_LINE,					// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_L + MX_FS_TOGGLE_W + 3 + MX_FS_ADV_LABEL_W,	// iLeft
			MX_FS_ADV_T + 5,						// iTop
			MX_FS_W - MX_FS_L * 2 - MX_FS_TOGGLE_W - 3 - MX_FS_ADV_LABEL_W,	// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | SS_ETCHEDHORZ,	// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_REQUIRE_NULL,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_L + 7,							// iLeft
			MX_FS_NULL_T,							// iTop
			MX_FS_COL_W * 2,						// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_7E15CAB1_Re_quire_Null_After_String ),	// pwcText
			_LEN_7E15CAB1,		// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_FSI_MATCH_GROUP,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_L,								// iLeft
			MX_FS_MATCH_T,							// iTop
			MX_FS_W - MX_FS_L * 2,					// dwWidth
			MX_FS_MATCH_H,							// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_B806141B_Matching_Characters ),	// pwcText
			_LEN_B806141B,				// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_LETTERS,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL0_L,							// iLeft
			MX_FS_MATCH_ROW( 0 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_64A17F58__Letters_A__Z ),	// pwcText
			_LEN_64A17F58,					// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_NUMBERS,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL0_L,							// iLeft
			MX_FS_MATCH_ROW( 1 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_253543CE__Numbers_0__9 ),	// pwcText
			_LEN_253543CE,					// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_UNDERSCORES,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL0_L,							// iLeft
			MX_FS_MATCH_ROW( 2 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_1EFFD45A__Underscores ),		// pwcText
			_LEN_1EFFD45A,					// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_SYMBOLS,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL0_L,							// iLeft
			MX_FS_MATCH_ROW( 3 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_8D897FA7_S_ymbols ),			// pwcText
			_LEN_8D897FA7,						// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_CUSTOM,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL0_L,							// iLeft
			MX_FS_MATCH_ROW( 4 ) + 2,				// iTop
			MX_FS_CUSTOM_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_2D096C2C_Cust_om_ ),			// pwcText
			_LEN_2D096C2C,						// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_INTL_LETTERS,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL1_L,							// iLeft
			MX_FS_MATCH_ROW( 0 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_8579CC97_All__International_Letters ),	// pwcText
			_LEN_8579CC97,		// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_INTL_NUMBERS,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL1_L,							// iLeft
			MX_FS_MATCH_ROW( 1 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_B56583D9_All_International_Num_bers ),	// pwcText
			_LEN_B56583D9,		// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_SPACES,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL1_L,							// iLeft
			MX_FS_MATCH_ROW( 2 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_BFFB70CB_S_paces ),			// pwcText
			_LEN_BFFB70CB,							// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_FSI_LINEFEEDS,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL1_L,							// iLeft
			MX_FS_MATCH_ROW( 3 ),					// iTop
			MX_FS_COL_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_C6DD8D75_Line_feeds ),		// pwcText
			_LEN_C6DD8D75,						// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_EDIT,							// ltType
			MX_FSI_CUSTOM_EDIT,						// wId
			WC_EDITW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_COL1_L,							// iLeft
			MX_FS_MATCH_ROW( 4 ),					// iTop
			MX_FS_W - MX_FS_L - MX_GROUP_RIGHT - MX_FS_COL1_L,	// dwWidth
			MX_DEF_EDIT_HEIGHT,						// dwHeight
			MX_EDITSTYLE,							// dwStyle
			WS_EX_CLIENTEDGE,						// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_FSI_FIND,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			MX_FS_W - MX_FS_L - MX_DEF_BUTTON_WIDTH * 2 - 4,	// iLeft
			MX_FS_BUTTON_T,							// iTop
			MX_DEF_BUTTON_WIDTH,					// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,			// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_C07B399F__Find ),			// pwcText
			_LEN_C07B399F,							// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_FSI_CANCEL,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_FS_W - MX_FS_L - MX_DEF_BUTTON_WIDTH,	// iLeft
			MX_FS_BUTTON_T,							// iTop
			MX_DEF_BUTTON_WIDTH,					// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_BUTTONSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ),			// pwcText
			_LEN_51BAC044,							// sTextLen
			MX_FSI_DIALOG,							// dwParentId
		},
	};

#undef MX_FS_H
#undef MX_FS_BUTTON_T
#undef MX_FS_MATCH_H
#undef MX_FS_MATCH_ROW
#undef MX_FS_CUSTOM_W
#undef MX_FS_COL1_L
#undef MX_FS_COL_W
#undef MX_FS_COL0_L
#undef MX_FS_MATCH_T
#undef MX_FS_NULL_T
#undef MX_FS_ADV_LABEL_W
#undef MX_FS_TOGGLE_W
#undef MX_FS_ADV_T
#undef MX_FS_TOP_H
#undef MX_FS_ROW1_T
#undef MX_FS_ROW0_T
#undef MX_FS_TYPE_W
#undef MX_FS_MIN_W
#undef MX_FS_CTRL_L
#undef MX_FS_LABEL_W
#undef MX_FS_IN_L
#undef MX_FS_RANGE_W
#undef MX_FS_RANGE_L
#undef MX_FS_TARGET_W
#undef MX_FS_W
#undef MX_FS_L

	// == Functions.
	/**
	 * Shows the Find Strings dialog.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
	 *
	 * \param _pwParent The parent window.
	 * \param _fspParms The settings.
	 * \return Returns TRUE if Find was pressed (the settings are then valid).
	 **/
	DWORD CFindStringsLayout::CreateFindStringsDialog( CWidget * _pwParent, MX_FIND_STRINGS_PARMS &_fspParms ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlFindStringsDialog, std::size( m_wlFindStringsDialog ),
			vLayouts,
			sStringsW,
			sStrings );

		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlFindStringsDialog ), _pwParent, reinterpret_cast<uint64_t>(&_fspParms) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return ipProc > 0 ? TRUE : FALSE;
	}

}	// namespace mx
