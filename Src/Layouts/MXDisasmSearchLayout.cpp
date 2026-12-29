#include "MXDisasmSearchLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_SRD_W													300
#define MX_SRD_H													140

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CDisasmSearchLayout::m_wlDialog[] = {
		{
			MX_DISASSEMBLER_SEARCH,				// ltType
			MX_SI_DIALOG,				// wId
			nullptr,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			0,				// iLeft
			0,				// iTop
			MX_SRD_W,				// dwWidth
			MX_SRD_H,				// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,				// dwStyleEx
			MX_MAKE_WCHAR( _T_699CCB3A_Find ), _LEN_699CCB3A,							// pwcText, sTextLen
			MX_SI_NONE,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SI_TEXT_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			9,				// iTop
			40,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_E5B8BBC4_F_ind_ ), _LEN_E5B8BBC4,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_SI_TEXT,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			50,				// iLeft
			7,				// iTop
			MX_SRD_W - 57,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE | WS_VSCROLL,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SI_KIND_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			26,				// iTop
			40,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_C86B5370__Look_for_ ), _LEN_C86B5370,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_SI_KIND,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			50,				// iLeft
			24,				// iTop
			MX_SRD_W - 57,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SI_HELP,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			50,				// iLeft
			42,				// iTop
			MX_SRD_W - 57,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 3,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SI_CASE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			50,				// iLeft
			70,				// iTop
			110,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_136D24C3_Match__case ), _LEN_136D24C3,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SI_BACKWARD,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			165,				// iLeft
			70,				// iTop
			MX_SRD_W - 172,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_8B22067F_Search__backward ), _LEN_8B22067F,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SI_ALL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			50,				// iLeft
			83,				// iTop
			MX_SRD_W - 57,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_1E83C0E9_List_every__match_in_the_Search_Results_pane ), _LEN_1E83C0E9,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SI_SPACES,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			62,				// iLeft
			96,				// iTop
			MX_SRD_W - 69,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_B9A5271C_Search_every_address__space ), _LEN_B9A5271C,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SI_ERROR,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_SRD_H - MX_DEF_BUTTON_HEIGHT - 8 - MX_DEF_STATIC_HEIGHT - 2,				// iTop
			MX_SRD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_SI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_SRD_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_SRD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_C07B399F__Find ), _LEN_C07B399F,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_SI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_SRD_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_SRD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ), _LEN_51BAC044,							// pwcText, sTextLen
			MX_SI_DIALOG,	// dwParentId
		},
	};

#undef MX_SRD_H
#undef MX_SRD_W

	// == Functions.
	/**
	 * Shows the dialog modally.
	 *
	 * \param _pwParent The parent.
	 * \param _ui64Data The data given to the dialog (a CDisasmSearchDialog::MX_DATA pointer).
	 * \return Returns TRUE if the user clicked Find.
	 **/
	DWORD CDisasmSearchLayout::CreateSearchDialog( CWidget * _pwParent, uint64_t _ui64Data ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlDialog, std::size( m_wlDialog ),
			vLayouts,
			sStringsW,
			sStrings );
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlDialog ), _pwParent, _ui64Data );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return ipProc > 0 ? TRUE : FALSE;
	}

}	// namespace mx
