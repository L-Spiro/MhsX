#include "MXDisasmEnumLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_END_W													320
#define MX_END_H													240

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CDisasmEnumLayout::m_wlDialog[] = {
		{
			MX_DISASSEMBLER_ENUMS,				// ltType
			MX_EI_DIALOG,				// wId
			nullptr,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			0,				// iLeft
			0,				// iTop
			MX_END_W,				// dwWidth
			MX_END_H,				// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,				// dwStyleEx
			MX_MAKE_WCHAR( _T_772A3488_Enumerations ), _LEN_772A3488,							// pwcText, sTextLen
			MX_EI_NONE,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_EI_HELP,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			MX_END_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 3,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_323FC1D9_Write_enumerations_in_C___Put_flags_before_enum_for_bit_fields__which_are_shown_as_members_joined_by_____Values_may_be_numbers__characters__earlier_members__and_expressions_of_them_ ), _LEN_323FC1D9,							// pwcText, sTextLen
			MX_EI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_EI_TEXT,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			7,				// iLeft
			7 + MX_DEF_STATIC_HEIGHT * 3 + 4,				// iTop
			MX_END_W - 14,				// dwWidth
			MX_END_H - (7 + MX_DEF_STATIC_HEIGHT * 3 + 4) - MX_DEF_BUTTON_HEIGHT - 8 - MX_DEF_STATIC_HEIGHT - 4,				// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_EI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_EI_ERROR,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_END_H - MX_DEF_BUTTON_HEIGHT - 8 - MX_DEF_STATIC_HEIGHT - 2,				// iTop
			MX_END_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_EI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_EI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_END_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_END_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_556E2892__OK ), _LEN_556E2892,							// pwcText, sTextLen
			MX_EI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_EI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_END_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_END_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D179B23F__Cancel ), _LEN_D179B23F,							// pwcText, sTextLen
			MX_EI_DIALOG,	// dwParentId
		},
	};

#undef MX_END_H
#undef MX_END_W

	// == Functions.
	/**
	 * Shows the dialog modally.
	 *
	 * \param _pwParent The parent.
	 * \param _ui64Data The data given to the dialog (a CDisasmEnumDialog::MX_DATA pointer).
	 * \return Returns TRUE if the user clicked OK.
	 **/
	DWORD CDisasmEnumLayout::CreateEnumDialog( CWidget * _pwParent, uint64_t _ui64Data ) {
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
