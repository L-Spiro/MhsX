#include "MXDisasmRawLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_RBD_W													232
#define MX_RBD_H													180

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CDisasmRawLayout::m_wlDialog[] = {
		{
			MX_DISASSEMBLER_RAW,				// ltType
			MX_RBI_DIALOG,				// wId
			nullptr,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			0,				// iLeft
			0,				// iTop
			MX_RBD_W,				// dwWidth
			MX_RBD_H,				// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,				// dwStyleEx
			MX_MAKE_WCHAR( _T_18B37ED9_Open_Raw_Binary ), _LEN_18B37ED9,							// pwcText, sTextLen
			MX_RBI_NONE,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_RBI_FILE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			218,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_RBI_GROUP_ISA,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			20,				// iTop
			218,				// dwWidth
			32,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_B710F0FD_Instruction_Set ), _LEN_B710F0FD,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_RBI_ISA,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			14,				// iLeft
			33,				// iTop
			204,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_GROUPBOX,				// ltType
			MX_RBI_GROUP_PLACE,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			57,				// iTop
			218,				// dwWidth
			98,				// dwHeight
			MX_GROUPSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_E7378182_Placement__hexadecimal_ ), _LEN_E7378182,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_RBI_BASE_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			72,				// iTop
			66,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_52BCE675_Load_address_ ), _LEN_52BCE675,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_RBI_BASE,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			84,				// iLeft
			70,				// iTop
			134,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_RBI_OFFSET_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			88,				// iTop
			66,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_A4A30FDE_File_offset_ ), _LEN_A4A30FDE,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_RBI_OFFSET,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			84,				// iLeft
			86,				// iTop
			134,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_RBI_LENGTH_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			104,				// iTop
			66,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_FEDDA09D_Length_ ), _LEN_FEDDA09D,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_RBI_LENGTH,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			84,				// iLeft
			102,				// iTop
			134,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_RBI_ENTRY_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			120,				// iTop
			66,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_159A1099_Entry_point_ ), _LEN_159A1099,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_RBI_ENTRY,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			84,				// iLeft
			118,				// iTop
			134,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_RBI_NOTE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			14,				// iLeft
			135,				// iTop
			204,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 2,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_AFF87792_Leave_Length_or_Entry_Point_empty_for_the_rest_of_the_file_and_the_start_ ), _LEN_AFF87792,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_RBI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			MX_RBD_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_RBD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D736D92D_OK ), _LEN_D736D92D,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_RBI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_RBD_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_RBD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,				// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ), _LEN_51BAC044,							// pwcText, sTextLen
			MX_RBI_DIALOG,	// dwParentId
		},
	};

#undef MX_RBD_H
#undef MX_RBD_W

	// == Functions.
	/**
	 * Shows the Open Raw Binary dialog.  Makes an in-memory copy of the layouts so it can decode strings.
	 *
	 * \param _pwParent The parent window.
	 * \param _ui64Data The data given to the dialog (a CDisasmRawDialog::MX_DATA pointer).
	 * \return Returns TRUE if the user clicked OK.
	 **/
	DWORD CDisasmRawLayout::CreateRawDialog( CWidget * _pwParent, uint64_t _ui64Data ) {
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
