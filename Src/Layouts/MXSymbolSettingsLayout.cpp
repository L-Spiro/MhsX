#include "MXSymbolSettingsLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_SSD_W													300
#define MX_SSD_H													336

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CSymbolSettingsLayout::m_wlDialog[] = {
		{
			MX_SYMBOL_SETTINGS,										// ltType
			MX_SSI_DIALOG,											// wId
			nullptr,												// lpwcClass
			TRUE,													// bEnabled
			FALSE,													// bActive
			0,														// iLeft
			0,														// iTop
			MX_SSD_W,												// dwWidth
			MX_SSD_H,												// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,												// dwStyleEx
			MX_MAKE_WCHAR( _T_72AF9047_Symbol_Settings ), _LEN_72AF9047,							// pwcText, sTextLen
			MX_SSI_NONE,											// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_SSI_GROUP_LOCAL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			286,				// dwWidth
			91,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_91C88FDC_Local_Symbol_Search ), _LEN_91C88FDC,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_PATHS,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			19,				// iTop
			272,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_64A4BDF8_Search_folders__one_per_line__searched_in_order__ ), _LEN_64A4BDF8,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_SSI_PATHS,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			29,				// iTop
			272,				// dwWidth
			36,				// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_CACHE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			71,				// iTop
			272,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D7B9D3C9_Symbol_cache_folder__empty_for_the_default__ ), _LEN_D7B9D3C9,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_SSI_CACHE,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			80,				// iTop
			272,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_SSI_GROUP_SERVERS,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			104,				// iTop
			286,				// dwWidth
			97,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_7763FFFC_Symbol_Servers ), _LEN_7763FFFC,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SSI_MICROSOFT,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			116,				// iTop
			272,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_A26D98C4_Use_the__Microsoft_public_symbol_server ), _LEN_A26D98C4,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_SERVERS,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			130,				// iTop
			272,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_349B80DF_Additional_servers__one_http_or_https_URL_per_line__ ), _LEN_349B80DF,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_SSI_SERVERS,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			140,				// iTop
			272,				// dwWidth
			28,				// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_PRIVATE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			174,				// iTop
			272,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_6C0D3F43_Private_server__optional__tried_last__ ), _LEN_6C0D3F43,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_SSI_PRIVATE,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			183,				// iTop
			272,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_SSI_GROUP_BEHAVIOR,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			207,				// iTop
			286,				// dwWidth
			87,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_C2DDC2E6_Behavior ), _LEN_C2DDC2E6,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SSI_AUTOLOAD,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			219,				// iTop
			272,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_996E02FC__Load_matching_symbols_automatically__local_folders_and_cache_only_ ), _LEN_996E02FC,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_SSI_OFFLINE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			231,				// iTop
			272,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D3FC7362__Offline_mode__never_contact_symbol_servers_ ), _LEN_D3FC7362,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_LIMIT,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			246,				// iTop
			110,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_36C082DB_Cache_size_limit__MiB__ ), _LEN_36C082DB,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_SSI_LIMIT,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			128,				// iLeft
			244,				// iTop
			60,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE | ES_NUMBER,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_TIMEOUT,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			262,				// iTop
			110,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_9FFC293F_Search_timeout__seconds__ ), _LEN_9FFC293F,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_SSI_TIMEOUT,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			128,				// iLeft
			260,				// iTop
			60,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE | ES_NUMBER,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_LABEL_CHECKSUM,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			278,				// iTop
			110,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_A63B35AE_Checksum_verification_ ), _LEN_A63B35AE,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_SSI_CHECKSUM,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			128,				// iLeft
			276,				// iTop
			158,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_SSI_NOTE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			300,				// iTop
			286,				// dwWidth
			16,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_79B7F903_Paths_stored_in_images_are_treated_as_untrusted_hints__PE_Works_never_opens_network_locations_named_by_them_ ), _LEN_79B7F903,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_SSI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			MX_SSD_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_SSD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D736D92D_OK ), _LEN_D736D92D,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_SSI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_SSD_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_SSD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ), _LEN_51BAC044,							// pwcText, sTextLen
			MX_SSI_DIALOG,	// dwParentId
		},
	};

#undef MX_SSD_H
#undef MX_SSD_W

	// == Functions.
	/**
	 * Shows the Symbol Settings dialog.  Makes an in-memory copy of the layouts so it can decode strings.
	 *
	 * \param _pwParent The parent window.
	 * \param _psSettings The settings to edit; changed only if the user clicks OK.
	 * \return Returns TRUE if the user clicked OK.
	 **/
	DWORD CSymbolSettingsLayout::CreateSymbolSettingsDialog( CWidget * _pwParent, CSymbolManager::MX_SETTINGS * _psSettings ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlDialog, std::size( m_wlDialog ),
			vLayouts,
			sStringsW,
			sStrings );
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlDialog ), _pwParent, reinterpret_cast<uint64_t>(_psSettings) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return ipProc > 0 ? TRUE : FALSE;
	}

}	// namespace mx
