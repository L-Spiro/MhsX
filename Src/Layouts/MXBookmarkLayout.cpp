#include "MXBookmarkLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_BK_L														7
#define MX_BK_LABEL_W												52
#define MX_BK_CTRL_L												(MX_BK_L + MX_BK_LABEL_W + 2)
#define MX_BK_CTRL_W												158
#define MX_BK_W														(MX_BK_CTRL_L + MX_BK_CTRL_W + MX_BK_L)
#define MX_BK_ROW_H													16
#define MX_BK_ROW( ROW )											(7 + MX_BK_ROW_H * (ROW))
#define MX_BK_GROUP_T												(MX_BK_ROW( 3 ) + 2)
#define MX_BK_IN_L													(MX_BK_L + MX_GROUP_LEFT)
#define MX_BK_IN_W													(MX_BK_W - MX_BK_IN_L * 2)
#define MX_BK_GROW( ROW )											(MX_BK_GROUP_T + MX_GROUP_TOP + 15 * (ROW))
#define MX_BK_GROUP_H												(MX_BK_GROW( 3 ) - MX_BK_GROUP_T + MX_GROUP_BOTTOM - 3)
#define MX_BK_CUSTOM_W												76
#define MX_BK_COLOR_LABEL_W											24
#define MX_BK_COLOR_W												36
#define MX_BK_FORE_L												(MX_BK_IN_L + MX_BK_CUSTOM_W + 4)
#define MX_BK_BACK_L												(MX_BK_FORE_L + MX_BK_COLOR_LABEL_W + MX_BK_COLOR_W + 8)
#define MX_BK_RADIO_W												80
#define MX_BK_INFO_T												(MX_BK_GROUP_T + MX_BK_GROUP_H + 7)
#define MX_BK_INFO_H												12
#define MX_BK_BUTTON_T												(MX_BK_INFO_T + MX_BK_INFO_H * 2 + 6)
#define MX_BK_BUTTON_GAP											4
#define MX_BK_H														(MX_BK_BUTTON_T + MX_DEF_BUTTON_HEIGHT + MX_BK_L)

	// == Members.
	// The layout of the Add/Edit Bookmark dialog.
	LSW_WIDGET_LAYOUT CBookmarkLayout::m_wlBookmarkDialog[] = {
		{
			MX_BOOKMARK_DIALOG,						// ltType
			MX_BI_DIALOG,							// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			MX_BK_W,								// dwWidth
			MX_BK_H,								// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,	// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,	// dwStyleEx
			MX_MAKE_WCHAR( _T_2CD5D1C1_Add_Bookmark ),	// pwcText
			_LEN_2CD5D1C1,						// sTextLen
			MX_BI_NONE,								// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_NAME_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_L,								// iLeft
			MX_BK_ROW( 0 ) + 2,						// iTop
			MX_BK_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_9AE72FE5__Name_ ),			// pwcText
			_LEN_9AE72FE5,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_EDIT,							// ltType
			MX_BI_NAME_EDIT,						// wId
			WC_EDITW,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			MX_BK_CTRL_L,							// iLeft
			MX_BK_ROW( 0 ),							// iTop
			MX_BK_CTRL_W,							// dwWidth
			MX_DEF_EDIT_HEIGHT,						// dwHeight
			MX_EDITSTYLE,							// dwStyle
			WS_EX_CLIENTEDGE,						// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_TYPE_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_L,								// iLeft
			MX_BK_ROW( 1 ) + 2,						// iTop
			MX_BK_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_31E4EF95__Type_ ),			// pwcText
			_LEN_31E4EF95,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_BI_TYPE_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_CTRL_L,							// iLeft
			MX_BK_ROW( 1 ),							// iTop
			MX_BK_CTRL_W,							// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE_LIST,						// dwStyle
			MX_COMBOSTYLEEX_LIST,					// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_ARRAY_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_L,								// iLeft
			MX_BK_ROW( 2 ) + 2,						// iTop
			MX_BK_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_6B965601__Array_Size_ ),	// pwcText
			_LEN_6B965601,						// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_BI_ARRAY_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_CTRL_L,							// iLeft
			MX_BK_ROW( 2 ),							// iTop
			MX_BK_CTRL_W,							// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE,							// dwStyle
			MX_COMBOSTYLEEX_LIST,					// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_BI_ADVANCED_GROUP,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_L,								// iLeft
			MX_BK_GROUP_T,							// iTop
			MX_BK_W - MX_BK_L * 2,					// dwWidth
			MX_BK_GROUP_H,							// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_45F80A27_Advanced ),		// pwcText
			_LEN_45F80A27,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_BI_MOVE_CHECK,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_IN_L,								// iLeft
			MX_BK_GROW( 0 ),						// iTop
			MX_BK_IN_W,								// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_41D357EB__Move_Bookmark_with_Cursor ),	// pwcText
			_LEN_41D357EB,		// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_BI_CUSTOM_COLOR_CHECK,				// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_IN_L,								// iLeft
			MX_BK_GROW( 1 ) + 2,					// iTop
			MX_BK_CUSTOM_W,							// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_CF1BDF22_Use_Custom__Color_ ),	// pwcText
			_LEN_CF1BDF22,				// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_FORE_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_FORE_L,							// iLeft
			MX_BK_GROW( 1 ) + 3,					// iTop
			MX_BK_COLOR_LABEL_W,					// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_7F0BA2C2_Fo_re_ ),			// pwcText
			_LEN_7F0BA2C2,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COLORBUTTON,						// ltType
			MX_BI_FORE_COLOR,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_FORE_L + MX_BK_COLOR_LABEL_W,		// iLeft
			MX_BK_GROW( 1 ),						// iTop
			MX_BK_COLOR_W,							// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_BUTTONSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_BACK_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_BACK_L,							// iLeft
			MX_BK_GROW( 1 ) + 3,					// iTop
			MX_BK_COLOR_LABEL_W,					// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_CB0AC260__Back_ ),			// pwcText
			_LEN_CB0AC260,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COLORBUTTON,						// ltType
			MX_BI_BACK_COLOR,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_BACK_L + MX_BK_COLOR_LABEL_W,		// iLeft
			MX_BK_GROW( 1 ),						// iTop
			MX_BK_COLOR_W,							// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_BUTTONSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_RADIO,							// ltType
			MX_BI_LITTLE_RADIO,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_IN_L,								// iLeft
			MX_BK_GROW( 2 ) + 2,					// iTop
			MX_BK_RADIO_W,							// dwWidth
			MX_DEF_RADIO_HEIGHT,					// dwHeight
			MX_RADIOSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_765001B1__Little_Endian ),	// pwcText
			_LEN_765001B1,					// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_RADIO,							// ltType
			MX_BI_BIG_RADIO,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_IN_L + MX_BK_RADIO_W,				// iLeft
			MX_BK_GROW( 2 ) + 2,					// iTop
			MX_BK_RADIO_W,							// dwWidth
			MX_DEF_RADIO_HEIGHT,					// dwHeight
			MX_RADIOSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_1E8A1125_B_ig_Endian ),		// pwcText
			_LEN_1E8A1125,						// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_START_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_L,								// iLeft
			MX_BK_INFO_T,							// iTop
			MX_BK_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE | WS_GROUP,				// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_8A9E9B5E_Start_Address_ ),	// pwcText
			_LEN_8A9E9B5E,					// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_START_VALUE,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_CTRL_L,							// iLeft
			MX_BK_INFO_T,							// iTop
			MX_BK_CTRL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_SIZE_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_L,								// iLeft
			MX_BK_INFO_T + MX_BK_INFO_H,			// iTop
			MX_BK_LABEL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_785F5159_Size_ ),			// pwcText
			_LEN_785F5159,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_BI_SIZE_VALUE,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_CTRL_L,							// iLeft
			MX_BK_INFO_T + MX_BK_INFO_H,			// iTop
			MX_BK_CTRL_W,							// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_BI_OK,								// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			MX_BK_W - MX_BK_L - MX_DEF_BUTTON_WIDTH * 2 - MX_BK_BUTTON_GAP,	// iLeft
			MX_BK_BUTTON_T,							// iTop
			MX_DEF_BUTTON_WIDTH,					// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,			// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_9E0BC3EB__Add ),			// pwcText
			_LEN_9E0BC3EB,								// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_BI_CANCEL,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_BK_W - MX_BK_L - MX_DEF_BUTTON_WIDTH,	// iLeft
			MX_BK_BUTTON_T,							// iTop
			MX_DEF_BUTTON_WIDTH,					// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_BUTTONSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ),			// pwcText
			_LEN_51BAC044,							// sTextLen
			MX_BI_DIALOG,							// dwParentId
		},
	};

	// == Functions.
	/**
	 * Shows the Add/Edit Bookmark dialog.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
	 *
	 * \param _pwParent The parent window.
	 * \param _bpParms The bookmark on input and the bookmark entered on output.
	 * \return Returns TRUE if the user pressed Add/Update.
	 **/
	DWORD CBookmarkLayout::CreateBookmarkDialog( CWidget * _pwParent, MX_BOOKMARK_PARMS &_bpParms ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlBookmarkDialog, std::size( m_wlBookmarkDialog ),
			vLayouts,
			sStringsW,
			sStrings );

		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlBookmarkDialog ), _pwParent, reinterpret_cast<uint64_t>(&_bpParms) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return ipProc > 0 ? TRUE : FALSE;
	}

}	// namespace mx
