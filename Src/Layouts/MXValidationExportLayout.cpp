#include "MXValidationExportLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_VED_W													360
#define MX_VED_H													280

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CValidationExportLayout::m_wlDialog[] = {
		{
			MX_VALIDATION_EXPORT,									// ltType
			MX_VEI_DIALOG,											// wId
			nullptr,												// lpwcClass
			TRUE,													// bEnabled
			FALSE,													// bActive
			0,														// iLeft
			0,														// iTop
			MX_VED_W,												// dwWidth
			MX_VED_H,												// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,												// dwStyleEx
			MX_MAKE_WCHAR( _T_DC957DD1_Export_Validation_Report ), _LEN_DC957DD1,						// pwcText, sTextLen
			MX_VEI_NONE,											// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_VEI_GROUP_FORMAT,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			158,				// dwWidth
			32,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D91677E9_Format ), _LEN_D91677E9,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_VEI_FORMAT,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			19,				// iTop
			144,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_VEI_GROUP_INCLUDE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			171,				// iLeft
			7,				// iTop
			MX_VED_W - 171 - 7,				// dwWidth
			32,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_BF105517_Include ), _LEN_BF105517,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_VEI_INCLUDE,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			178,				// iLeft
			19,				// iTop
			MX_VED_W - 178 - 14,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_VEI_PREVIEW_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			45,				// iTop
			MX_VED_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_763816AC_Preview ), _LEN_763816AC,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_VEI_PREVIEW,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			55,				// iTop
			MX_VED_W - 14,				// dwWidth
			MX_VED_H - 55 - MX_DEF_BUTTON_HEIGHT - 12,				// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_VEI_NOTE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_VED_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_VED_W - MX_DEF_BUTTON_WIDTH * 3 - 7 - 8 - 14,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_4C9CA84B_Each_result_lists_its_rule__result__category__structure__offset__observed_and_expected_values__explanation__and_recommended_action_ ), _LEN_4C9CA84B,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_VEI_COPY,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_VED_W - MX_DEF_BUTTON_WIDTH * 3 - 7 - 8,				// iLeft
			MX_VED_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_446FE619__Copy ), _LEN_446FE619,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_VEI_SAVE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			MX_VED_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_VED_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_1AC14664__Save_As___ ), _LEN_1AC14664,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_VEI_CLOSE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_VED_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_VED_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D2C0AEC0_Close ), _LEN_D2C0AEC0,							// pwcText, sTextLen
			MX_VEI_DIALOG,	// dwParentId
		},
	};

#undef MX_VED_H
#undef MX_VED_W

	// == Functions.
	/**
	 * Shows the Export Validation Report dialog.  Makes an in-memory copy of the layouts so it can decode strings.
	 *
	 * \param _pwParent The parent window.
	 * \param _pveExport The state of the dialog.
	 * \return Returns TRUE if a report was saved.
	 **/
	DWORD CValidationExportLayout::CreateValidationExportDialog( CWidget * _pwParent, MX_VALIDATION_EXPORT_STATE * _pveExport ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlDialog, std::size( m_wlDialog ),
			vLayouts,
			sStringsW,
			sStrings );
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlDialog ), _pwParent, reinterpret_cast<uint64_t>(_pveExport) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return ipProc > 0 ? TRUE : FALSE;
	}

}	// namespace mx
