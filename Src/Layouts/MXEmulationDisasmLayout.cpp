#include "MXEmulationDisasmLayout.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>


namespace mx {

#define MX_EDD_W													280
#define MX_EDD_MSG_H												(MX_DEF_STATIC_HEIGHT * 4)
#define MX_EDD_CHECK1_T												(7 + MX_EDD_MSG_H + 6)
#define MX_EDD_CHECK2_T												(MX_EDD_CHECK1_T + MX_DEF_CHECK_HEIGHT + 4)
#define MX_EDD_H													(MX_EDD_CHECK2_T + MX_DEF_CHECK_HEIGHT + 8 + MX_DEF_BUTTON_HEIGHT + 4)
#define MX_EDD_BUTTON_W												(MX_DEF_BUTTON_WIDTH + 30)

	// == Members.
	/** The layout of the dialog. */
	LSW_WIDGET_LAYOUT CEmulationDisasmLayout::m_wlDialog[] = {
		{
			MX_EMULATION_DISASM,			// ltType
			MX_EDI_DIALOG,					// wId
			nullptr,						// lpwcClass
			TRUE,							// bEnabled
			FALSE,							// bActive
			0,								// iLeft
			0,								// iTop
			MX_EDD_W,						// dwWidth
			MX_EDD_H,						// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,				// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,				// dwStyleEx
			MX_MAKE_WCHAR( _T_201878F1_Emulated_Memory ), _LEN_201878F1,							// pwcText, sTextLen
			MX_EDI_NONE,					// dwParentId
		},
		{
			LSW_LT_LABEL,					// ltType
			MX_EDI_MESSAGE,					// wId
			WC_STATICW,						// lpwcClass
			TRUE,							// bEnabled
			FALSE,							// bActive
			7,								// iLeft
			7,								// iTop
			MX_EDD_W - 14,					// dwWidth
			MX_EDD_MSG_H,					// dwHeight
			MX_STATICSTYLE,					// dwStyle
			0,								// dwStyleEx
			nullptr,
			0,								// pwcText, sTextLen
			MX_EDI_DIALOG,					// dwParentId
		},
		{
			LSW_LT_CHECK,					// ltType
			MX_EDI_SYSTEM,					// wId
			WC_BUTTONW,						// lpwcClass
			TRUE,							// bEnabled
			FALSE,							// bActive
			7,								// iLeft
			MX_EDD_CHECK1_T,				// iTop
			MX_EDD_W - 14,					// dwWidth
			MX_DEF_CHECK_HEIGHT,			// dwHeight
			MX_CHECKSTYLE,					// dwStyle
			0,								// dwStyleEx
			MX_MAKE_WCHAR( _T_D10DCBC3_Don___t_ask_again_for_this__system_ ), _LEN_D10DCBC3,		// pwcText, sTextLen
			MX_EDI_DIALOG,					// dwParentId
		},
		{
			LSW_LT_CHECK,					// ltType
			MX_EDI_ALL,						// wId
			WC_BUTTONW,						// lpwcClass
			TRUE,							// bEnabled
			FALSE,							// bActive
			7,								// iLeft
			MX_EDD_CHECK2_T,				// iTop
			MX_EDD_W - 14,					// dwWidth
			MX_DEF_CHECK_HEIGHT,			// dwHeight
			MX_CHECKSTYLE,					// dwStyle
			0,								// dwStyleEx
			MX_MAKE_WCHAR( _T_08FDB3BC_Don___t__ask_again_ ), _LEN_08FDB3BC,		// pwcText, sTextLen
			MX_EDI_DIALOG,					// dwParentId
		},
		{
			LSW_LT_BUTTON,					// ltType
			MX_EDI_OPEN,					// wId
			WC_BUTTONW,						// lpwcClass
			TRUE,							// bEnabled
			TRUE,							// bActive
			MX_EDD_W - MX_EDD_BUTTON_W * 2 - 7 - 4,		// iLeft
			MX_EDD_H - MX_DEF_BUTTON_HEIGHT - 4,		// iTop
			MX_EDD_BUTTON_W,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,			// dwHeight
			MX_DEFBUTTONSTYLE | WS_GROUP,	// dwStyle
			0,								// dwStyleEx
			MX_MAKE_WCHAR( _T_191D3079__Open_The_Codefather ), _LEN_191D3079,		// pwcText, sTextLen
			MX_EDI_DIALOG,					// dwParentId
		},
		{
			LSW_LT_BUTTON,					// ltType
			MX_EDI_NOT_NOW,					// wId
			WC_BUTTONW,						// lpwcClass
			TRUE,							// bEnabled
			FALSE,							// bActive
			MX_EDD_W - MX_EDD_BUTTON_W - 7,	// iLeft
			MX_EDD_H - MX_DEF_BUTTON_HEIGHT - 4,		// iTop
			MX_EDD_BUTTON_W,				// dwWidth
			MX_DEF_BUTTON_HEIGHT,			// dwHeight
			MX_BUTTONSTYLE,					// dwStyle
			0,								// dwStyleEx
			MX_MAKE_WCHAR( _T_4DCDDD1F__Not_Now ), _LEN_4DCDDD1F,		// pwcText, sTextLen
			MX_EDI_DIALOG,					// dwParentId
		},
	};

#undef MX_EDD_BUTTON_W
#undef MX_EDD_H
#undef MX_EDD_CHECK2_T
#undef MX_EDD_CHECK1_T
#undef MX_EDD_MSG_H
#undef MX_EDD_W

	// == Functions.
	/**
	 * Shows the dialog modally.
	 *
	 * \param _pwParent The parent.
	 * \param _ui64Data The data given to the dialog (a CEmulationDisasmDialog::MX_DATA pointer).
	 * \return Returns TRUE if the user answered (with either button).
	 **/
	DWORD CEmulationDisasmLayout::CreateEmulationDisasmDialog( CWidget * _pwParent, uint64_t _ui64Data ) {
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
