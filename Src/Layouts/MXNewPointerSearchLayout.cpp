#include "MXNewPointerSearchLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "../System/MXSystem.h"
#include "MXLayoutManager.h"
#include <Base/LSWBase.h>


namespace mx {

#define MX_SEARCH_W									230
#define MX_SEARCH_GROUP_TOP							MX_TOP_JUST
#define MX_L_0										MX_EVEN_DIVIDE( MX_SEARCH_W - (MX_LEFT_ALIGN + MX_GROUP_LEFT * 2), MX_LEFT_ALIGN + MX_GROUP_LEFT, 2, 0 )
#define MX_L_1										MX_EVEN_DIVIDE( MX_SEARCH_W - (MX_LEFT_ALIGN + MX_GROUP_LEFT * 2), MX_LEFT_ALIGN + MX_GROUP_LEFT, 2, 1 )
#define MX_L_2										MX_EVEN_DIVIDE( MX_SEARCH_W - (MX_LEFT_ALIGN + MX_GROUP_LEFT * 2), MX_LEFT_ALIGN + MX_GROUP_LEFT, 2, 2 )
#define MX_ROW_H									(MX_DEF_STATIC_HEIGHT + MX_DEF_COMBO_HEIGHT + 2)
#define MX_ROW_0									(MX_SEARCH_GROUP_TOP + MX_GROUP_TOP)
#define MX_ROW_1									(MX_ROW_0 + MX_ROW_H)
#define MX_ROW_2									(MX_ROW_1 + MX_ROW_H)
#define MX_SEARCH_GROUP_HEIGHT						(MX_ROW_H * 3 + MX_GROUP_TOP + MX_GROUP_BOTTOM - 2)
#define MX_OPTIONS_TOP								(MX_SEARCH_GROUP_HEIGHT + MX_SEARCH_GROUP_TOP)
#define MX_OPTIONS_H								(MX_GROUP_TOP + MX_GROUP_BOTTOM + MX_DEF_CHECK_HEIGHT * 3 + MX_DEF_BUTTON_HEIGHT)
#define MX_SEARCH_RANGE_TOP							(MX_OPTIONS_TOP + MX_OPTIONS_H)
#define MX_SEARCH_RANGE_H							(MX_GROUP_TOP + MX_GROUP_BOTTOM + MX_DEF_STATIC_HEIGHT + MX_DEF_COMBO_HEIGHT)
#define MX_DESC_H									(MX_DEF_STATIC_HEIGHT * 4)
#define MX_SEARCH_H									(MX_SEARCH_RANGE_TOP + MX_SEARCH_RANGE_H + 2 + MX_DESC_H + 2 + MX_DEF_BUTTON_HEIGHT + MX_TOP_JUST)

	// == Members.
	/** The layout of the New Pointer Search dialog. */
	LSW_WIDGET_LAYOUT CNewPointerSearchLayout::m_wlNewPointerSearchDialog[] = {
		{
			MX_NEW_POINTER_SEARCH,					// ltType
			MX_NPSI_DIALOG,							// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			MX_SEARCH_W,							// dwWidth
			MX_SEARCH_H,							// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,	// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,	// dwStyleEx
			MX_MAKE_WCHAR( _T_A26A67DC_Pointer_Search ),	// pwcText
			_LEN_A26A67DC,					// sTextLen
			MX_NPSI_NONE,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_NPSI_OK,								// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			MX_LEFT_ALIGN,							// iLeft
			MX_SEARCH_H - MX_TOP_JUST - MX_DEF_BUTTON_HEIGHT,	// iTop
			MX_DEF_BUTTON_WIDTH,					// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_DEFBUTTONSTYLE,						// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_D736D92D_OK ),				// pwcText
			_LEN_D736D92D,								// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_NPSI_CANCEL,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_SEARCH_W - MX_DEF_BUTTON_WIDTH - MX_LEFT_ALIGN,	// iLeft
			MX_SEARCH_H - MX_TOP_JUST - MX_DEF_BUTTON_HEIGHT,	// iTop
			MX_DEF_BUTTON_WIDTH,					// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_BUTTONSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ),			// pwcText
			_LEN_51BAC044,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_NPSI_SEARCH_GROUP,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_LEFT_ALIGN,							// iLeft
			MX_SEARCH_GROUP_TOP,					// iTop
			MX_SEARCH_W - (MX_LEFT_ALIGN * 2),		// dwWidth
			MX_SEARCH_GROUP_HEIGHT,					// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_B35CDE91_Search ),			// pwcText
			_LEN_B35CDE91,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_PTR_SIZE_LABEL,					// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_ROW_0,								// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_A0434EDB_Pointer_Type_ ),	// pwcText
			_LEN_A0434EDB,					// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_EVALUATION_TYPE_LABEL,			// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_ROW_0,								// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_92EDFE2F_Evaluation_Type ),	// pwcText
			_LEN_92EDFE2F,					// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_PTR_SIZE_VAL_LABEL,				// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_ROW_0 + MX_DEF_STATIC_HEIGHT + 2,	// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_NPSI_EVALUATION_TYPE_COMBO,			// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_ROW_0 + MX_DEF_STATIC_HEIGHT,		// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE_LIST,						// dwStyle
			MX_COMBOSTYLEEX_LIST,					// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_LVAL_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_ROW_1,								// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_6FFEDEBB_Target_ ),			// pwcText
			_LEN_6FFEDEBB,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_RVAL_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_ROW_1,								// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_B09DF1A4_To_ ),				// pwcText
			_LEN_B09DF1A4,								// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_NPSI_LVAL_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_ROW_1 + MX_DEF_STATIC_HEIGHT,		// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_NPSI_RVAL_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_ROW_1 + MX_DEF_STATIC_HEIGHT,		// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_EXP_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_ROW_2,								// iTop
			MX_L_2 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_36D5BFC6_Value_______Dereference_Via_____ ),	// pwcText
			_LEN_36D5BFC6,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_NPSI_EXP_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_ROW_2 + MX_DEF_STATIC_HEIGHT,		// iTop
			MX_L_2 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_NPSI_OPTIONS_GROUP,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_LEFT_ALIGN,							// iLeft
			MX_OPTIONS_TOP,							// iTop
			MX_SEARCH_W - (MX_LEFT_ALIGN * 2),		// dwWidth
			MX_OPTIONS_H,							// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_1F88C31B_Options ),			// pwcText
			_LEN_1F88C31B,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_NPSI_STATIC_ONLY,					// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_OPTIONS_TOP + MX_GROUP_TOP,			// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_DAB59814_Find_Only_Static_Pointers ),	// pwcText
			_LEN_DAB59814,		// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_NPSI_INVERT,							// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_OPTIONS_TOP + MX_GROUP_TOP,			// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_EE3A07C4_Invert_Search ),	// pwcText
			_LEN_EE3A07C4,					// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_NPSI_MISALIGNED,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_OPTIONS_TOP + MX_GROUP_TOP + MX_DEF_CHECK_HEIGHT,	// iTop
			MX_L_2 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_4BB8E162_Include_Pointers_to_Misaligned_Addresses ),	// pwcText
			_LEN_4BB8E162,	// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_CHECK,							// ltType
			MX_NPSI_SAO_CHECK,						// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_OPTIONS_TOP + MX_GROUP_TOP + MX_DEF_CHECK_HEIGHT * 2,	// iTop
			MX_L_2 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_CHECK_HEIGHT,					// dwHeight
			MX_CHECKSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_6D3BB054_Enable____Same_as_Original____Subsearch ),	// pwcText
			_LEN_6D3BB054,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_BUTTON,							// ltType
			MX_NPSI_GENERAL_SEARCH_OPTIONS_BUTTON,	// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_OPTIONS_TOP + MX_GROUP_TOP + MX_DEF_CHECK_HEIGHT * 3,	// iTop
			MX_L_2 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_BUTTON_HEIGHT,					// dwHeight
			MX_BUTTONSTYLE,							// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			MX_MAKE_WCHAR( _T_5FE14262_General_Search_Options ),	// pwcText
			_LEN_5FE14262,			// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_GROUPBOX,						// ltType
			MX_NPSI_SEARCH_RANGE_GROUP,				// wId
			WC_BUTTONW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_LEFT_ALIGN,							// iLeft
			MX_SEARCH_RANGE_TOP,					// iTop
			MX_SEARCH_W - (MX_LEFT_ALIGN * 2),		// dwWidth
			MX_SEARCH_RANGE_H,						// dwHeight
			MX_GROUPSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_8436D248_Search_Range ),		// pwcText
			_LEN_8436D248,					// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_FROM_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_SEARCH_RANGE_TOP + MX_GROUP_TOP,		// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_857372A6_From_ ),			// pwcText
			_LEN_857372A6,							// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_TO_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_SEARCH_RANGE_TOP + MX_GROUP_TOP,		// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_STATIC_HEIGHT,					// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			MX_MAKE_WCHAR( _T_B09DF1A4_To_ ),				// pwcText
			_LEN_B09DF1A4,								// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_NPSI_FROM_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_0,									// iLeft
			MX_SEARCH_RANGE_TOP + MX_GROUP_TOP + MX_DEF_STATIC_HEIGHT,	// iTop
			MX_L_1 - MX_L_0 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_COMBOBOX,						// ltType
			MX_NPSI_TO_COMBO,						// wId
			WC_COMBOBOXW,							// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_L_1,									// iLeft
			MX_SEARCH_RANGE_TOP + MX_GROUP_TOP + MX_DEF_STATIC_HEIGHT,	// iTop
			MX_L_2 - MX_L_1 - (MX_LEFT_ALIGN),		// dwWidth
			MX_DEF_COMBO_HEIGHT,					// dwHeight
			MX_COMBOSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
		{
			LSW_LT_LABEL,							// ltType
			MX_NPSI_DESC_LABEL,						// wId
			WC_STATICW,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			MX_LEFT_ALIGN,							// iLeft
			MX_SEARCH_RANGE_TOP + MX_SEARCH_RANGE_H + 2,	// iTop
			MX_SEARCH_W - (MX_LEFT_ALIGN * 2),		// dwWidth
			MX_DESC_H,								// dwHeight
			MX_STATICSTYLE,							// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_NPSI_DIALOG,							// dwParentId
		},
	};

#undef MX_SEARCH_H
#undef MX_DESC_H
#undef MX_SEARCH_RANGE_H
#undef MX_SEARCH_RANGE_TOP
#undef MX_OPTIONS_H
#undef MX_OPTIONS_TOP
#undef MX_SEARCH_GROUP_HEIGHT
#undef MX_ROW_2
#undef MX_ROW_1
#undef MX_ROW_0
#undef MX_ROW_H
#undef MX_L_2
#undef MX_L_1
#undef MX_L_0
#undef MX_SEARCH_GROUP_TOP
#undef MX_SEARCH_W

	// == Functions.
	/**
	 * Creates the New Pointer Search dialog.  Makes an in-memory copy of the LSW_WIDGET_LAYOUT's so it can decode strings etc.
	 *
	 * \param _pwParent The parent window.
	 * \param _pmhMemHack The CMemHack object.
	 * \return Returns TRUE if a search was started.
	 **/
	DWORD CNewPointerSearchLayout::CreateNewPointerSearchDialog( CWidget * _pwParent, CMemHack * _pmhMemHack ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlNewPointerSearchDialog, std::size( m_wlNewPointerSearchDialog ),
			vLayouts,
			sStringsW,
			sStrings );

		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlNewPointerSearchDialog ), _pwParent, reinterpret_cast<uint64_t>(_pmhMemHack) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return (ipProc != 0) ? TRUE : FALSE;
	}

}	// namespace mx
