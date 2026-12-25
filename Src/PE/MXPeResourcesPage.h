#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeResourcePreview.h"
#include "MXPeResources.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mx {

	/**
	 * The Resources page: a resource tree, type-specific previews, properties, and raw data for the selected resource, extraction of one
	 *	or every resource, and staged editing (add, replace, delete, and structured edits of string tables, version information, and
	 *	manifests) with undo, a review of the pending changes, and a rebuilt copy of the file.
	 **/
	class CPeResourcesPage : public CPeControl {
	public :
		CPeResourcesPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Show a structure on the PE Structure page (the offset is the lParam of its item). */
			MX_A_OPEN_IN_HEX,											/**< Select bytes of the file in Deus Hex Machina. */
			MX_A_OPEN_FILE,												/**< Open a file in PE Works. */
		};

		/** The inline panels. */
		enum MX_PANEL : uint32_t {
			MX_P_NONE,													/**< No panel. */
			MX_P_ADD,													/**< Add a resource. */
			MX_P_REPLACE,												/**< Replace the selected resource. */
			MX_P_EXTRACT,												/**< Extract the selected resource. */
			MX_P_EXTRACT_ALL,											/**< Extract every resource. */
			MX_P_DELETE,												/**< Delete the selected resource. */
			MX_P_REVIEW,												/**< Review the pending changes. */
		};

		/** The structured editors. */
		enum MX_EDITOR : uint32_t {
			MX_E_NONE,													/**< No editor. */
			MX_E_STRINGS,												/**< A string-table block. */
			MX_E_VERSION,												/**< Version information. */
			MX_E_MANIFEST,												/**< A manifest. */
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_PREVIEW,												/**< Preview. */
			MX_IT_PROPERTIES,											/**< Properties. */
			MX_IT_RAW,													/**< Raw Data. */
		};

		/** The number of single-line edit controls the editors can use. */
		static const size_t												MX_EDIT_POOL = 24;

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_FILTER												= 600,
			MX_CI_LANGUAGE,
			MX_CI_ADD,
			MX_CI_REPLACE,
			MX_CI_EXTRACT,
			MX_CI_DELETE,
			MX_CI_EXTRACT_ALL,
			MX_CI_UNDO,
			MX_CI_REVIEW,
			MX_CI_PANEL_TYPE,
			MX_CI_PANEL_FORMAT,
			MX_CI_PANEL_NAME,
			MX_CI_PANEL_LANG,
			MX_CI_PANEL_PATH,
			MX_CI_PANEL_BROWSE,
			MX_CI_PANEL_CANCEL,
			MX_CI_PANEL_OK,
			MX_CI_PANEL_SAVE,
			MX_CI_PANEL_TABLE,
			MX_CI_EXPAND_ALL,
			MX_CI_COLLAPSE_ALL,
			MX_CI_TREE,
			MX_CI_TABS,
			MX_CI_BACKGROUND,
			MX_CI_ZOOM,
			MX_CI_EDIT,
			MX_CI_PREVIEW,
			MX_CI_HEX,
			MX_CI_DETAIL,
			MX_CI_PROPERTIES,
			MX_CI_STRUCTURE,
			MX_CI_OPEN_IN_HEX,
			MX_CI_EDITOR_TEXT,
			MX_CI_EDITOR_CHECK,
			MX_CI_EDITOR_CANCEL,
			MX_CI_EDITOR_STAGE,
			MX_CI_EDITOR_EDIT0,
		};


		// == Functions.
		/**
		 * Fills the page from a PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was filled.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Gets the number of language entries in the working document.
		 *
		 * \return Returns the number of entries.
		 **/
		size_t															EntryCount() const { return m_rResources.Entries().size(); }

		/**
		 * Gets the text for the status bar (the selected resource).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the state of the working document for the status bar.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													EditStateText() const;

		/**
		 * Builds the page as text (the summary, the tree, and the inspector).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Gets the display name of a language ID.
		 *
		 * \param _ui16Lang The language ID.
		 * \return Returns the name (such as "English (United States)"), "Neutral", or "Unknown".
		 **/
		static CSecureWString											LanguageName( uint16_t _ui16Lang );

		/**
		 * Sets the function called to act on the window (structure, hex, or opening a file).
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS), an offset, a size, and a file.
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t, const std::wstring & )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called when the selection or the working document changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Types.
		/** A row of the resource tree. */
		struct MX_TREE_ROW {
			uint32_t													ui32Level = 0;								/**< 0 type, 1 name, 2 language. */
			CPeResources::MX_ID											idType;										/**< The type. */
			CPeResources::MX_ID											idName;										/**< The name (levels 1 and 2). */
			size_t														sEntry = SIZE_MAX;							/**< The entry (level 2). */
			std::wstring												wsKey;										/**< The expansion key (levels 0 and 1). */
			bool														bExpanded = false;							/**< True if the row is expanded. */
			size_t														sCount = 0;									/**< The language entries below the row. */
			bool														bModified = false;							/**< True if an entry below the row has pending changes. */
		};

		/** An extraction format. */
		struct MX_FORMAT {
			CSecureWString												swsName;									/**< The name shown. */
			std::wstring												wsExtension;								/**< The file extension (with the dot). */
			bool														bNative = false;							/**< True for a converted (native) format. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The working document. */
		CPeResources													m_rResources;
		/** The rows of the tree. */
		std::vector<MX_TREE_ROW>										m_vRows;
		/** The expanded type and name keys. */
		std::set<std::wstring>											m_sExpanded;
		/** The key of the selected entry, or 0. */
		uint64_t														m_ui64SelKey = 0;
		/** The selected entry, or SIZE_MAX. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** The filter text, in lower case. */
		CSecureWString													m_swsFilter;
		/** The language filter, or 0xFFFFFFFF for every language. */
		uint32_t														m_ui32LangFilter = 0xFFFFFFFF;
		/** The language IDs offered by the language drop-down (after "All languages"). */
		std::vector<uint16_t>											m_vLangChoices;
		/** The searchable text of each entry, by key. */
		std::map<uint64_t, std::pair<const void *, CSecureWString>>		m_mHay;
		/** The number of entries that pass the filters. */
		size_t															m_sVisibleEntries = 0;
		/** The open panel (MX_PANEL). */
		uint32_t														m_ui32Panel = MX_P_NONE;
		/** The message of the panel. */
		CSecureWString													m_swsPanelMessage;
		/** True if the panel message is an error. */
		bool															m_bPanelError = false;
		/** The extraction formats offered by the panel. */
		std::vector<MX_FORMAT>											m_vFormats;
		/** The open editor (MX_EDITOR). */
		uint32_t														m_ui32Editor = MX_E_NONE;
		/** The message of the editor. */
		CSecureWString													m_swsEditorMessage;
		/** The version strings being edited. */
		std::vector<CPeResourceFormats::MX_VERSION_STRING>				m_vEditStrings;
		/** The labels of the editor fields. */
		std::vector<CSecureWString>										m_vEditorLabels;
		/** The selected rendition, control, or menu item of the preview. */
		size_t															m_sPreviewSel = SIZE_MAX;
		/** The background of image previews. */
		uint32_t														m_ui32Background = CPeResourcePreview::MX_B_CHECKER;
		/** The zoom of image previews. */
		uint32_t														m_ui32Zoom = CPeResourcePreview::MX_Z_FIT;
		/** For each row of the detail table, the entry it navigates to (group images), or SIZE_MAX. */
		std::vector<size_t>												m_vDetailTargets;
		/** True if the preview tab shows the preview control. */
		bool															m_bShowPreview = false;
		/** True if the preview tab shows the detail table. */
		bool															m_bShowDetail = false;
		/** True if the preview tab shows the property grid. */
		bool															m_bShowGrid = false;
		/** True if the preview tab shows the Background and Zoom drop-downs. */
		bool															m_bShowImageOptions = false;
		/** True if the selected resource has a structured editor. */
		bool															m_bEditable = false;
		/** The line under the preview tab's heading. */
		CSecureWString													m_swsPreviewTitle;
		/** The heading of the detail table and its right-hand note. */
		CSecureWString													m_swsDetailTitle;
		/** The right-hand note of the detail-table heading. */
		CSecureWString													m_swsDetailNote;
		/** The line under the preview. */
		CSecureWString													m_swsPreviewNote;
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;

		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The language drop-down. */
		CWidget *														m_pwLanguage = nullptr;
		/** The toolbar buttons (Add, Replace, Extract, Delete, Extract All, Undo, and Review Changes). */
		CWidget *														m_pwTools[7] = {};
		/** The panel's type drop-down (editable). */
		CWidget *														m_pwPanelType = nullptr;
		/** The panel's format drop-down. */
		CWidget *														m_pwPanelFormat = nullptr;
		/** The panel's name edit control. */
		CWidget *														m_pwPanelName = nullptr;
		/** The panel's language drop-down (editable). */
		CWidget *														m_pwPanelLang = nullptr;
		/** The panel's path edit control. */
		CWidget *														m_pwPanelPath = nullptr;
		/** The panel's Browse button. */
		CWidget *														m_pwPanelBrowse = nullptr;
		/** The panel's Cancel button. */
		CWidget *														m_pwPanelCancel = nullptr;
		/** The panel's action button. */
		CWidget *														m_pwPanelOk = nullptr;
		/** The panel's Save Copy As button (review). */
		CWidget *														m_pwPanelSave = nullptr;
		/** The panel's table (review). */
		CPeTable *														m_ptPanelTable = nullptr;
		/** The Expand All button. */
		CWidget *														m_pwExpandAll = nullptr;
		/** The Collapse All button. */
		CWidget *														m_pwCollapseAll = nullptr;
		/** The resource tree. */
		CPeTable *														m_ptTree = nullptr;
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The Background drop-down. */
		CWidget *														m_pwBackground = nullptr;
		/** The Zoom drop-down. */
		CWidget *														m_pwZoom = nullptr;
		/** The Edit button. */
		CWidget *														m_pwEdit = nullptr;
		/** The preview. */
		CPeResourcePreview *											m_prpPreview = nullptr;
		/** The hex view of the Raw Data tab. */
		CPeResourcePreview *											m_prpHex = nullptr;
		/** The detail table of the preview tab. */
		CPeTable *														m_ptDetail = nullptr;
		/** The property grid (preview information and the Properties tab). */
		CPePropertyGrid *												m_ppgProperties = nullptr;
		/** The Structure button. */
		CWidget *														m_pwStructure = nullptr;
		/** The Open in Hex button. */
		CWidget *														m_pwOpenInHex = nullptr;
		/** The multi-line editor (manifests). */
		CWidget *														m_pwEditorText = nullptr;
		/** The editor's check box. */
		CWidget *														m_pwEditorCheck = nullptr;
		/** The editor's Cancel button. */
		CWidget *														m_pwEditorCancel = nullptr;
		/** The editor's Stage Edit button. */
		CWidget *														m_pwEditorStage = nullptr;
		/** The single-line editors. */
		CWidget *														m_pwEditorEdits[MX_EDIT_POOL] = {};

		/** The card around the toolbar, in content coordinates. */
		LSW_RECT														m_rToolbarCard = {};
		/** The card around the panel, in content coordinates. */
		LSW_RECT														m_rPanelCard = {};
		/** The card around the tree, in content coordinates. */
		LSW_RECT														m_rTreeCard = {};
		/** The card around the inspector, in content coordinates. */
		LSW_RECT														m_rInspectorCard = {};
		/** The positions of drawn labels, in content coordinates. */
		std::vector<std::pair<POINT, CSecureWString>>					m_vLabels;
		/** The top of the tree's footer, in content coordinates. */
		int																m_iTreeFootY = 0;
		/** The top of the inspector heading, in content coordinates. */
		int																m_iInspHeadY = 0;
		/** The top of the preview title line, in content coordinates. */
		int																m_iPreviewTitleY = 0;
		/** The top of the detail-table heading, in content coordinates (0 if hidden). */
		int																m_iDetailHeadY = 0;
		/** The top of the preview note, in content coordinates (0 if hidden). */
		int																m_iPreviewNoteY = 0;
		/** The top of the Raw Data heading, in content coordinates (0 if hidden). */
		int																m_iRawHeadY = 0;
		/** The top of the editor message, in content coordinates (0 if hidden). */
		int																m_iEditorMsgY = 0;
		/** The top of the panel message, in content coordinates. */
		int																m_iPanelMsgY = 0;
		/** The top of the mapping line under the inspector buttons, in content coordinates. */
		int																m_iMappingY = 0;
		/** The top of the review summary, in content coordinates (0 if hidden). */
		int																m_iReviewY = 0;
		/** The lines of the review summary. */
		std::vector<CSecureWString>										m_vReviewLines;
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;

		/** The function called to act on the window. */
		std::function<void ( uint32_t, uint64_t, uint64_t, const std::wstring & )>	m_fOnAction;
		/** The function called when the selection changes. */
		std::function<void ()>											m_fOnSelChanged;


		// == Functions.
		/**
		 * Creates the children.
		 *
		 * \return Returns true if every child was created.
		 **/
		bool															CreateChildren();

		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Rebuilds the summary, the language drop-down, and the tree after the working document changes.
		 **/
		void															Refresh();

		/**
		 * Rebuilds the tree rows from the filters and the expansion state.
		 **/
		void															RebuildTree();

		/**
		 * Fills the inspector for the selected entry.
		 **/
		void															UpdateInspector();

		/**
		 * Fills the preview tab for the selected entry.
		 *
		 * \param _bNoteOnly If true, only the line under the preview is updated (after the user selects a rendition, control, or menu).
		 **/
		void															FillPreview( bool _bNoteOnly = false );

		/**
		 * Fills the Properties tab for the selected entry.
		 **/
		void															FillProperties();

		/**
		 * Selects an entry, expanding its type and name.
		 *
		 * \param _sEntry The entry.
		 **/
		void															SelectEntry( size_t _sEntry );

		/**
		 * Enables and disables the toolbar and inspector buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Determines whether an entry passes the language filter and the filter text.
		 *
		 * \param _sEntry The entry.
		 * \return Returns true if the entry is shown.
		 **/
		bool															Matches( size_t _sEntry );

		/**
		 * Builds the searchable text of an entry (its identifiers, language, and decoded textual content).
		 *
		 * \param _sEntry The entry.
		 * \return Returns the lower-case text.
		 **/
		CSecureWString													Haystack( size_t _sEntry ) const;

		/**
		 * Opens an inline panel.
		 *
		 * \param _ui32Panel The panel (MX_PANEL).
		 **/
		void															OpenPanel( uint32_t _ui32Panel );

		/**
		 * Performs the action of the open panel.
		 **/
		void															PanelOk();

		/**
		 * Lets the user choose the file or folder for the open panel.
		 **/
		void															PanelBrowse();

		/**
		 * Fills the review table and summary.
		 **/
		void															FillReview();

		/**
		 * Rebuilds the file with the pending changes and writes it to a new path chosen by the user.
		 **/
		void															SaveCopy();

		/**
		 * Opens a structured editor for the selected entry.
		 **/
		void															OpenEditor();

		/**
		 * Closes the editor.
		 **/
		void															CloseEditor();

		/**
		 * Serializes the editor's fields and stages the result.
		 **/
		void															StageEditor();

		/**
		 * Gets the extraction formats of an entry.
		 *
		 * \param _sEntry The entry.
		 * \return Returns the formats (the first is the default).
		 **/
		std::vector<MX_FORMAT>											FormatsFor( size_t _sEntry ) const;

		/**
		 * Converts an entry to a file.
		 *
		 * \param _sEntry The entry.
		 * \param _bNative True for the native format, false for the raw payload.
		 * \param _vOut Receives the file.
		 * \param _wsExtension Receives the extension (with the dot).
		 * \return Returns false if the native conversion failed (the raw payload is not used instead).
		 **/
		bool															BuildFile( size_t _sEntry, bool _bNative, std::vector<uint8_t> &_vOut, std::wstring &_wsExtension ) const;

		/**
		 * Gets a suggested file name for an entry (without a folder).
		 *
		 * \param _sEntry The entry.
		 * \param _wsExtension The extension.
		 * \return Returns the name.
		 **/
		std::wstring													SuggestedName( size_t _sEntry, const std::wstring &_wsExtension ) const;

		/**
		 * Gets the image entry an icon or cursor group refers to.
		 *
		 * \param _sGroup The group entry.
		 * \param _geEntry The group directory entry.
		 * \return Returns the image entry, or SIZE_MAX.
		 **/
		size_t															GroupImage( size_t _sGroup, const CPeResourceFormats::MX_GROUP_ENTRY &_geEntry ) const;

		/**
		 * Formats a type for display ("Icon Group (RT_GROUP_ICON)" or the identifier).
		 *
		 * \param _idType The type.
		 * \return Returns the text.
		 **/
		static CSecureWString											TypeLabel( const CPeResources::MX_ID &_idType );

		/**
		 * Gets the icon of a resource type.
		 *
		 * \param _idType The type.
		 * \return Returns the Segoe MDL2 Assets glyph.
		 **/
		static wchar_t													TypeIcon( const CPeResources::MX_ID &_idType );

		/**
		 * Formats a language for display ("English (United States) (1033)").
		 *
		 * \param _ui16Lang The language ID.
		 * \return Returns the text.
		 **/
		static CSecureWString											LanguageLabel( uint16_t _ui16Lang );

		/**
		 * Formats a byte count with thousands separators ("4,264 B").
		 *
		 * \param _ui64Bytes The count.
		 * \return Returns the text.
		 **/
		static CSecureWString											BytesText( uint64_t _ui64Bytes );

		/**
		 * Parses a language typed by the user (decimal, 0x hexadecimal, or the start of a drop-down entry).
		 *
		 * \param _wsText The text.
		 * \param _ui16Lang Receives the language ID.
		 * \return Returns false if the text is not a language ID.
		 **/
		static bool														ParseLanguage( const std::wstring &_wsText, uint16_t &_ui16Lang );

		/**
		 * Makes a resource identifier usable as a file or folder name.
		 *
		 * \param _wsName The name.
		 * \return Returns the sanitized name.
		 **/
		static std::wstring												SanitizeName( const std::wstring &_wsName );

		/**
		 * Reads a file.
		 *
		 * \param _wsPath The file.
		 * \param _vData Receives the bytes.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the file was read.
		 **/
		static bool														ReadFileBytes( const std::wstring &_wsPath, std::vector<uint8_t> &_vData, std::wstring &_wsError );

		/**
		 * Writes a file (replacing it).
		 *
		 * \param _wsPath The file.
		 * \param _vData The bytes.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the file was written.
		 **/
		static bool														WriteFileBytes( const std::wstring &_wsPath, const std::vector<uint8_t> &_vData, std::wstring &_wsError );

		/**
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

		/**
		 * Gets the width of the content area.
		 *
		 * \return Returns the width of the content area.
		 **/
		int																ContentWidth() const;

		/**
		 * Gets the top of the first card.
		 *
		 * \return Returns the top of the first card in content coordinates.
		 **/
		static int														HeaderBottom();

		/**
		 * Gets the width of a button that shows its text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Shows or hides a control.
		 *
		 * \param _pwControl The control.
		 * \param _bShow True to show it.
		 **/
		static void														Show( CWidget * _pwControl, bool _bShow );

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called after scrolling.
		 **/
		virtual void													Scrolled() override { Layout(); }

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * WM_COMMAND from a child.
		 **/
		virtual LSW_HANDLED												Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_KEYDOWN.
		 **/
		virtual LSW_HANDLED												KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
