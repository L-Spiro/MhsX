#include "MXDisasmAssembleLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_ASD_W													330
#define MX_ASD_H													186
#define MX_ASD_MODE_Y												(7 + (MX_DEF_STATIC_HEIGHT + 3) * 2 + 2)
#define MX_ASD_RESULT_Y												(MX_ASD_MODE_Y + MX_DEF_RADIO_HEIGHT + 4 + MX_DEF_COMBO_HEIGHT + 5)
#define MX_ASD_CHECK_Y												(MX_ASD_RESULT_Y + MX_DEF_STATIC_HEIGHT * 2 + 4 + MX_DEF_COMBO_HEIGHT + 6)

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CDisasmAssembleLayout::m_wlDialog[] = {
		{
			MX_DISASSEMBLER_ASSEMBLE,				// ltType
			MX_AI_DIALOG,				// wId
			nullptr,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			0,				// iLeft
			0,				// iTop
			MX_ASD_W,				// dwWidth
			MX_ASD_H,				// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,				// dwStyleEx
			MX_MAKE_WCHAR( _T_F77ED112_Assemble ), _LEN_F77ED112,							// pwcText, sTextLen
			MX_AI_NONE,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_AI_WHERE,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE | SS_NOPREFIX | SS_ENDELLIPSIS,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_AI_CURRENT,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			7 + MX_DEF_STATIC_HEIGHT + 3,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE | SS_NOPREFIX | SS_ENDELLIPSIS,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_RADIO,				// ltType
			MX_AI_MODE_ASM,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_MODE_Y,				// iTop
			90,				// dwWidth
			MX_DEF_RADIO_HEIGHT,				// dwHeight
			MX_RADIOSTYLE | WS_GROUP,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_1A78671A__Instruction ), _LEN_1A78671A,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_RADIO,				// ltType
			MX_AI_MODE_BYTES,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			100,				// iLeft
			MX_ASD_MODE_Y,				// iTop
			90,				// dwWidth
			MX_DEF_RADIO_HEIGHT,				// dwHeight
			MX_RADIOSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D64DDC5F__Bytes ), _LEN_D64DDC5F,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_AI_TEXT,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			TRUE,			// bActive
			7,				// iLeft
			MX_ASD_MODE_Y + MX_DEF_RADIO_HEIGHT + 4,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE | WS_VSCROLL | WS_GROUP,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_AI_RESULT,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_RESULT_Y,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 2,				// dwHeight
			MX_STATICSTYLE | SS_NOPREFIX,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_AI_ENCODING_LABEL,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_RESULT_Y + MX_DEF_STATIC_HEIGHT * 2 + 6,				// iTop
			40,				// dwWidth
			MX_DEF_STATIC_HEIGHT,				// dwHeight
			MX_STATICSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_3734AF2B__Encoding_ ), _LEN_3734AF2B,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_COMBOBOX,				// ltType
			MX_AI_ENCODINGS,				// wId
			WC_COMBOBOXW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			50,				// iLeft
			MX_ASD_RESULT_Y + MX_DEF_STATIC_HEIGHT * 2 + 4,				// iTop
			MX_ASD_W - 57,				// dwWidth
			MX_DEF_COMBO_HEIGHT,				// dwHeight
			MX_COMBOSTYLE_LIST,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_AI_FILL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_CHECK_Y,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_561BF927__Fill_the_rest_of_the_last_instruction_replaced_with_NOPs ), _LEN_561BF927,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_CHECK,				// ltType
			MX_AI_KEEP,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_CHECK_Y + MX_DEF_CHECK_HEIGHT + 3,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_CHECK_HEIGHT,				// dwHeight
			MX_CHECKSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_CBAB2B5C__Keep_this_window_open_and_go_on_to_the_next_instruction ), _LEN_CBAB2B5C,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_AI_WARNING,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_CHECK_Y + (MX_DEF_CHECK_HEIGHT + 3) * 2 + 3,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 2,				// dwHeight
			MX_STATICSTYLE | SS_NOPREFIX,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_LABEL,				// ltType
			MX_AI_HELP,				// wId
			WC_STATICW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			7,				// iLeft
			MX_ASD_H - MX_DEF_BUTTON_HEIGHT - 6 - MX_DEF_STATIC_HEIGHT * 2,				// iTop
			MX_ASD_W - 14,				// dwWidth
			MX_DEF_STATIC_HEIGHT * 2,				// dwHeight
			MX_STATICSTYLE | SS_NOPREFIX,				// dwStyle
			0,				// dwStyleEx
			nullptr,
			0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_AI_OK,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_ASD_W - MX_DEF_BUTTON_WIDTH * 2 - 7 - 4,				// iLeft
			MX_ASD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_85BEE1FC__Assemble ), _LEN_85BEE1FC,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
		{
			LSW_LT_BUTTON,				// ltType
			MX_AI_CANCEL,				// wId
			WC_BUTTONW,				// lpwcClass
			TRUE,			// bEnabled
			FALSE,			// bActive
			MX_ASD_W - MX_DEF_BUTTON_WIDTH - 7,				// iLeft
			MX_ASD_H - MX_DEF_BUTTON_HEIGHT - 4,				// iTop
			MX_DEF_BUTTON_WIDTH,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,				// dwHeight
			MX_BUTTONSTYLE,				// dwStyle
			0,				// dwStyleEx
			MX_MAKE_WCHAR( _T_D2C0AEC0_Close ), _LEN_D2C0AEC0,							// pwcText, sTextLen
			MX_AI_DIALOG,	// dwParentId
		},
	};

#undef MX_ASD_CHECK_Y
#undef MX_ASD_RESULT_Y
#undef MX_ASD_MODE_Y
#undef MX_ASD_H
#undef MX_ASD_W

	// == Functions.
	/**
	 * Shows the dialog modally.
	 *
	 * \param _pwParent The parent.
	 * \param _ui64Data The data given to the dialog (a CDisasmAssembleDialog::MX_DATA pointer).
	 * \return Returns TRUE if at least one change was made.
	 **/
	DWORD CDisasmAssembleLayout::CreateAssembleDialog( CWidget * _pwParent, uint64_t _ui64Data ) {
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
