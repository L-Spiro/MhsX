#include "MXDisasmJumpLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_JAD_W													340
#define MX_JAD_H													250

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CDisasmJumpLayout::m_wlDialog[] = {
		{
			MX_DISASSEMBLER_JUMP,				// ltType
			MX_JI_DIALOG,				// wId
			nullptr,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			0,				// iLeft
			0,				// iTop
			MX_JAD_W,				// dwWidth
			MX_JAD_H,				// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,				// dwStyleEx
			MX_MAKE_WCHAR( _T_12895676_Jump_Anywhere ), _LEN_12895676,							// pwcText, sTextLen
			MX_JI_NONE,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_JI_HELP,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			MX_JAD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 2,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_4BB95253_Type_part_of_a_name__or_an_address_or_expression___Letters_can_be_skipped__cfw_finds_CreateFileW___Functions__labels__imports__strings__and_segments_are_searched_ ), _LEN_4BB95253,							// pwcText, sTextLen
			MX_JI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_EDIT,				// ltType
			MX_JI_TEXT,				// wId
			WC_EDITW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			7,				// iLeft
			7 + MX_DEF_STATIC_HEIGHT * 2 + 4,				// iTop
			MX_JAD_W - 14,				// dwWidth
			MX_DEF_EDIT_HEIGHT,				// dwHeight
			MX_EDITSTYLE,				// dwStyle
			WS_EX_CLIENTEDGE,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_JI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_JI_LIST,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7 + MX_DEF_STATIC_HEIGHT * 2 + 4 + MX_DEF_EDIT_HEIGHT + 4,				// iTop
			MX_JAD_W - 14,				// dwWidth
			MX_JAD_H - (7 + MX_DEF_STATIC_HEIGHT * 2 + 4 + MX_DEF_EDIT_HEIGHT + 4) - MX_DEF_BUTTON_HEIGHT - 10,				// dwHeight
			WS_CHILDWINDOW | SS_LEFT,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_JI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_JI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_JAD_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_JAD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_A1B4464B__Go ), _LEN_A1B4464B,							// pwcText, sTextLen
			MX_JI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_JI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_JAD_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_JAD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_51BAC044_Cancel ), _LEN_51BAC044,							// pwcText, sTextLen
			MX_JI_DIALOG,	// dwParentId
		},
	};

#undef MX_JAD_H
#undef MX_JAD_W

	// == Functions.
	/**
	 * Shows the dialog modally.
	 *
	 * \param _pwParent The parent.
	 * \param _ui64Data The data given to the dialog (a CDisasmJumpDialog::MX_DATA pointer).
	 * \return Returns TRUE if the user chose somewhere to go.
	 **/
	DWORD CDisasmJumpLayout::CreateJumpDialog( CWidget * _pwParent, uint64_t _ui64Data ) {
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
