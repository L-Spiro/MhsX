#include "MXEntropyExportLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_EED_W													230
#define MX_EED_H													236

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CEntropyExportLayout::m_wlDialog[] = {
		{
			MX_ENTROPY_EXPORT,										// ltType
			MX_EEI_DIALOG,											// wId
			nullptr,												// lpwcClass
			TRUE,													// bEnabled
			FALSE,													// bActive
			0,														// iLeft
			0,														// iTop
			MX_EED_W,												// dwWidth
			MX_EED_H,												// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,												// dwStyleEx
			MX_MAKE_WCHAR( _T_4740F363_Export_Entropy_Analysis ), _LEN_4740F363,							// pwcText, sTextLen
			MX_EEI_NONE,											// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_EEI_GROUP_FORMAT,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			216,				// dwWidth
			32,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D91677E9_Format ), _LEN_D91677E9,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_EEI_FORMAT,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			19,				// iTop
			202,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_EEI_GROUP_INCLUDE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			44,				// iTop
			216,				// dwWidth
			106,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_BF105517_Include ), _LEN_BF105517,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_SUMMARY,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			57,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_F80F879C_File_summary ), _LEN_F80F879C,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_PARAMETERS,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			70,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_8B33CA74_Analysis_parameters ), _LEN_8B33CA74,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_WINDOWS,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			83,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D5918E75_Individual_window_measurements ), _LEN_D5918E75,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_REGIONS,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			96,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_932EA157_PE_region_statistics ), _LEN_932EA157,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_HIGH,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			109,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_B48777C3_High_entropy_regions ), _LEN_B48777C3,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_LOW,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			122,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_17F5AC8F_Low_entropy_regions ), _LEN_17F5AC8F,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_EEI_INC_HISTOGRAMS,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			135,				// iTop
			202,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_677A734A_Byte_frequency_distributions ), _LEN_677A734A,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_EEI_GROUP_RANGE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			155,				// iTop
			216,				// dwWidth
			32,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_5246754D_Range ), _LEN_5246754D,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_EEI_RANGE,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			167,				// iTop
			202,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,												// pwcText
			0,														// sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_EEI_NOTE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			192,				// iTop
			216,				// dwWidth
			18,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_6D6C98DD_The_window_size__stride__and_thresholds_are_always_written_so_the_analysis_can_be_reproduced_ ), _LEN_6D6C98DD,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_EEI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			MX_EED_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_EED_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D736D92D_OK ), _LEN_D736D92D,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_EEI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_EED_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_EED_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ), _LEN_51BAC044,							// pwcText, sTextLen
			MX_EEI_DIALOG,	// dwParentId
		},
	};

#undef MX_EED_H
#undef MX_EED_W

	// == Functions.
	/**
	 * Shows the Export Entropy Analysis dialog.  Makes an in-memory copy of the layouts so it can decode strings.
	 *
	 * \param _pwParent The parent window.
	 * \param _peExport The options to edit; changed only if the user clicks OK.
	 * \return Returns TRUE if the user clicked OK.
	 **/
	DWORD CEntropyExportLayout::CreateEntropyExportDialog( CWidget * _pwParent, CPeEntropy::MX_EXPORT * _peExport ) {
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		CLayoutManager::UnencryptLayouts( m_wlDialog, std::size( m_wlDialog ),
			vLayouts,
			sStringsW,
			sStrings );
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( &vLayouts[0], std::size( m_wlDialog ), _pwParent, reinterpret_cast<uint64_t>(_peExport) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return ipProc > 0 ? TRUE : FALSE;
	}

}	// namespace mx
