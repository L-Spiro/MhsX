#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeLoadConfig.h"
#include "MXPeObject.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeLoadConfigDiagram
	 * \brief Draws the layout of a guard-table entry, or the bytes of the load configuration with their kinds.
	 **/
	class CPeLoadConfigDiagram : public CPeControl {
	public :
		CPeLoadConfigDiagram( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** What is drawn. */
		enum MX_MODE : uint32_t {
			MX_M_ENTRY,													/**< The layout of a guard-table entry. */
			MX_M_BYTES,													/**< Structure bytes. */
		};

		/** The kinds of bytes. */
		enum MX_BYTE_KIND : uint8_t {
			MX_BK_KNOWN,												/**< A known field. */
			MX_BK_NESTED,												/**< A member of a nested structure. */
			MX_BK_RESERVED,												/**< A reserved field. */
			MX_BK_UNKNOWN,												/**< Unknown trailing data. */
			MX_BK_TRUNCATED,											/**< A field cut off by the end of the structure. */
			MX_BK_MISSING,												/**< Declared but not readable. */
		};


		// == Types.
		/** The data to draw. */
		struct MX_DATA {
			bool														bValid = false;								/**< True if there is something to draw. */
			CSecureWString												swsMessage;									/**< Shown instead of the content. */
			uint32_t													ui32Extra = 0;								/**< Extra metadata bytes (MX_M_ENTRY). */
			uint32_t													ui32Base = 0;								/**< The structure offset of the first byte (MX_M_BYTES). */
			std::vector<uint8_t>										vBytes;										/**< The bytes (MX_M_BYTES). */
			std::vector<uint8_t>										vKinds;										/**< The kind of each byte (MX_BYTE_KIND). */
			uint32_t													ui32SelStart = 0;							/**< The first highlighted structure offset. */
			uint32_t													ui32SelSize = 0;							/**< The number of highlighted bytes. */
		};


		// == Functions.
		/**
		 * Sets what is drawn.
		 *
		 * \param _ui32Mode The mode (MX_MODE).
		 * \param _dData The data.
		 **/
		void															SetData( uint32_t _ui32Mode, const MX_DATA &_dData );

		/**
		 * Gets the height needed to draw everything.
		 *
		 * \param _iWidth The width.
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight( int _iWidth ) const { return Render( NULL, _iWidth ); }

		/**
		 * Gets the color of a kind of byte.
		 *
		 * \param _ui8Kind The kind (MX_BYTE_KIND).
		 * \return Returns the color.
		 **/
		static COLORREF													KindColor( uint8_t _ui8Kind );


	protected :
		// == Members.
		/** The mode. */
		uint32_t														m_ui32Mode = MX_M_ENTRY;
		/** The data. */
		MX_DATA															m_dData;


		// == Functions.
		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override { Render( _hDc, int( _rClient.Width() ) ); }

		/**
		 * Lays out and optionally draws the content.
		 *
		 * \param _hDc The device context, or NULL to measure only.
		 * \param _iWidth The width.
		 * \return Returns the height of the content.
		 **/
		int																Render( HDC _hDc, int _iWidth ) const;
	};

	/**
	 * Class CPeLoadConfigPage
	 * \brief The Load Configuration page: the fields of IMAGE_LOAD_CONFIG_DIRECTORY, guard flags, referenced tables, and mitigations.
	 **/
	class CPeLoadConfigPage : public CPeControl {
	public :
		CPeLoadConfigPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Select an item on the PE Structure page (the value is its lParam). */
			MX_A_FIELD_IN_HEX,											/**< Select structure bytes in Deus Hex Machina. */
			MX_A_TARGET_IN_HEX,											/**< Select the bytes a pointer refers to in Deus Hex Machina. */
			MX_A_DISASSEMBLE,											/**< Show code in the disassembler. */
			MX_A_GO_TO_SECTION,											/**< Show a section on the Sections page (the value is the section index). */
			MX_A_GO_TO_RELOCATION,										/**< Show the relocation that patches an RVA (the value is the RVA). */
			MX_A_GO_TO_IMPORT,											/**< Show an import (the value is its index in CPeObject::ImportFunctions()). */
		};

		/** Show filters. */
		enum MX_SHOW_FILTER : uint32_t {
			MX_SF_ALL,
			MX_SF_PRESENT,
			MX_SF_NONZERO,
			MX_SF_ZERO,
			MX_SF_NOT_PRESENT,
		};

		/** Address modes. */
		enum MX_ADDRESS_MODES : uint32_t {
			MX_AM_PREFERRED_VA,
			MX_AM_RVA,
			MX_AM_FILE_OFFSET,
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,
			MX_IT_FLAGS,
			MX_IT_TABLES,
			MX_IT_MITIGATIONS,
			MX_IT_RAW,
			MX_IT_VALIDATION,
		};

		/** Export formats. */
		enum MX_EXPORT_FORMAT : uint32_t {
			MX_EF_CSV,
			MX_EF_TSV,
			MX_EF_JSON,
			MX_EF_TEXT,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_DIRECTORY_IN_HEX										= 800,
			MX_CI_FILTER,
			MX_CI_GROUP,
			MX_CI_SHOW,
			MX_CI_ADDRESSES,
			MX_CI_LIST,
			MX_CI_FIELD_IN_HEX,
			MX_CI_FOLLOW_POINTER,
			MX_CI_TABS,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_INSPECT_TABLE,
			MX_CI_SLOT_TARGET_IN_HEX,
			MX_CI_SHOW_CLEAR,
			MX_CI_FLAGS,
			MX_CI_EXTRA,
			MX_CI_DIAGRAM,
			MX_CI_TABLE_CHOICE,
			MX_CI_TABLE,
			MX_CI_TABLE_IN_HEX,
			MX_CI_ENTRY_IN_HEX,
			MX_CI_TARGET_IN_HEX,
			MX_CI_DISASSEMBLE_TARGET,
			MX_CI_GO_TO_IMPORT,
			MX_CI_MITIGATIONS,
			MX_CI_SCOPE,
			MX_CI_CHECKS,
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
		 * Gets the load configuration (for other parts of MHS X).
		 *
		 * \return Returns the parsed directory.
		 **/
		const CPeLoadConfig &											LoadConfig() const { return m_lcConfig; }

		/**
		 * Gets the number of fields stored in the structure.
		 *
		 * \return Returns the number of known fields that are completely present.
		 **/
		size_t															StoredCount() const;

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selected field.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary and the shown fields.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, file offset or value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }

		/**
		 * Sets the function that tells whether a base relocation patches an RVA.
		 *
		 * \param _fFunc The function (RVA); it returns true if a relocation patches the RVA.
		 **/
		void															SetHasRelocation( const std::function<bool ( uint64_t )> &_fFunc ) { m_fHasRelocation = _fFunc; }


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The load configuration. */
		CPeLoadConfig													m_lcConfig;
		/** The selected field (the field count selects the unknown trailing data). */
		size_t															m_sSelField = SIZE_MAX;
		/** The fields shown. */
		std::vector<size_t>												m_vShown;
		/** The lowercase filter. */
		CSecureWString													m_swsFilter;
		/** The group filter (0 for all groups, otherwise MX_GROUP + 1). */
		uint32_t														m_ui32Group = 0;
		/** The show filter (MX_SHOW_FILTER). */
		uint32_t														m_ui32Show = MX_SF_ALL;
		/** The address mode (MX_ADDRESS_MODES). */
		uint32_t														m_ui32AddressMode = MX_AM_PREFERRED_VA;
		/** The selected referenced table (CPeLoadConfig::MX_TABLE_ID). */
		uint32_t														m_ui32Table = CPeLoadConfig::MX_TB_GFIDS;
		/** The selected entry of the referenced table. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** True to show clear guard flags. */
		bool															m_bShowClear = false;
		/** True to show the whole directory on the Raw Bytes tab. */
		bool															m_bRawAll = false;
		/** The extra metadata bytes shown in the entry diagram. */
		uint32_t														m_ui32Extra = 0;
		/** The result of the last export. */
		CSecureWString													m_swsMessage;
		/** True if the last export failed. */
		bool															m_bMessageError = false;
		/** The summary segments (label, value). */
		std::vector<std::pair<CSecureWString, CSecureWString>>			m_vSummary;

		/** The Directory in Hex button. */
		CWidget *														m_pwDirectoryInHex = nullptr;
		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The group drop-down. */
		CWidget *														m_pwGroup = nullptr;
		/** The show drop-down. */
		CWidget *														m_pwShow = nullptr;
		/** The address drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The field list. */
		CPeTable *														m_ptList = nullptr;
		/** Field in Hex and Follow Pointer. */
		CWidget *														m_pwButtons[2] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The left property grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The right property grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** Inspect Referenced Table and Slot Target in Hex. */
		CWidget *														m_pwDetailButtons[2] = {};
		/** The Show clear flags check box. */
		CWidget *														m_pwShowClear = nullptr;
		/** The guard-flag table. */
		CPeTable *														m_ptFlags = nullptr;
		/** The extra-metadata drop-down of the entry diagram. */
		CWidget *														m_pwExtra = nullptr;
		/** The diagram. */
		CPeLoadConfigDiagram *											m_plcdDiagram = nullptr;
		/** The table drop-down. */
		CWidget *														m_pwTableChoice = nullptr;
		/** The referenced-table entries. */
		CPeTable *														m_ptTable = nullptr;
		/** The referenced-table buttons. */
		CWidget *														m_pwTableButtons[5] = {};
		/** The mitigation table. */
		CPeTable *														m_ptMitigations = nullptr;
		/** The raw-bytes scope drop-down. */
		CWidget *														m_pwScope = nullptr;
		/** The validation table. */
		CPeTable *														m_ptChecks = nullptr;

		/** The message card (no directory). */
		LSW_RECT														m_rMessageCard = {};
		/** The toolbar card. */
		LSW_RECT														m_rToolbarCard = {};
		/** The list card. */
		LSW_RECT														m_rListCard = {};
		/** The inspector card. */
		LSW_RECT														m_rInspectorCard = {};
		/** The entry-diagram card on the Guard Flags tab. */
		LSW_RECT														m_rEntryCard = {};
		/** Label positions (Group, Show, Addresses). */
		POINT															m_ptLabels[3] = {};
		/** The top of the first card. */
		int																m_iCardsTop = 0;
		/** The top of the list footer. */
		int																m_iListFootY = 0;
		/** The top of the inspector header. */
		int																m_iInspectorHeadY = 0;
		/** The top of the content area of the inspector. */
		int																m_iContentTop = 0;
		/** The top of the header line of a tab (flags, table, or raw bytes). */
		int																m_iTabHeadY = 0;
		/** The top of the note under the flag table or the referenced table. */
		int																m_iNoteY = 0;
		/** The position of the label of the tab drop-down (table, extra bytes, or scope). */
		POINT															m_ptTabLabel = {};
		/** The top of the stride-mask line of the entry card. */
		int																m_iStrideY = 0;
		/** The top of the legend on the Raw Bytes tab. */
		int																m_iLegendY = 0;
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;

		/** The function called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** The function called after the selection changes. */
		std::function<void ()>											m_fOnSelChanged;
		/** The function that tells whether a base relocation patches an RVA. */
		std::function<bool ( uint64_t )>								m_fHasRelocation;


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
		 * Applies the filters and fills the list.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the list from m_vShown.
		 **/
		void															FillList();

		/**
		 * Fills the inspector for the selected field.
		 **/
		void															UpdateInspector();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Selects a referenced table on the Referenced Tables tab.
		 *
		 * \param _ui32Table The table (CPeLoadConfig::MX_TABLE_ID).
		 **/
		void															InspectTable( uint32_t _ui32Table );

		/**
		 * Performs Follow Pointer for the selected field.
		 **/
		void															FollowPointer();

		/**
		 * Shows the context menu of the list.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															ListMenu( INT _iX, INT _iY );

		/**
		 * Exports fields to a file.
		 *
		 * \param _vFields The fields (the field count selects the unknown trailing data).
		 **/
		void															ExportFields( const std::vector<size_t> &_vFields );

		/**
		 * Determines whether a field passes the filters.
		 *
		 * \param _sField The field (the field count selects the unknown trailing data).
		 * \return Returns true if the field matches.
		 **/
		bool															Matches( size_t _sField ) const;

		/**
		 * Gets the selected field.
		 *
		 * \return Returns the selected field, or nullptr.
		 **/
		const CPeLoadConfig::MX_FIELD *									SelectedField() const;

		/**
		 * Gets the number of unknown trailing bytes.
		 *
		 * \return Returns the bytes after the known fields.
		 **/
		uint32_t														TrailingSize() const;

		/**
		 * Gets the cells of a row.
		 *
		 * \param _sField The field (the field count selects the unknown trailing data).
		 * \return Returns the cells in column order.
		 **/
		std::vector<CSecureWString>										FieldCells( size_t _sField ) const;

		/**
		 * Formats the value of a field for the current address mode.
		 *
		 * \param _fField The field.
		 * \return Returns the value.
		 **/
		CSecureWString													ValueText( const CPeLoadConfig::MX_FIELD &_fField ) const;

		/**
		 * Formats the stored value of a field.
		 *
		 * \param _fField The field.
		 * \return Returns the value in hexadecimal, or a description.
		 **/
		CSecureWString													StoredText( const CPeLoadConfig::MX_FIELD &_fField ) const;

		/**
		 * Formats an RVA for the current address mode.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the address, or a dash if it has no file offset in File Offset mode.
		 **/
		CSecureWString													AddressText( uint32_t _ui32Rva ) const;

		/**
		 * Formats a VA.
		 *
		 * \param _ui64Va The VA.
		 * \return Returns the VA with the pointer width.
		 **/
		CSecureWString													VaText( uint64_t _ui64Va ) const;

		/**
		 * Gets the file offset of a field.
		 *
		 * \param _fField The field.
		 * \param _ui64Offset Receives the file offset.
		 * \return Returns true if the field has a file offset.
		 **/
		bool															FieldFileOffset( const CPeLoadConfig::MX_FIELD &_fField, uint64_t &_ui64Offset ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section.
		 * \return Returns the name, or an empty string.
		 **/
		CSecureWString													SectionName( size_t _sSection ) const;

		/**
		 * Gets the display name of a symbol.
		 *
		 * \param _sName The raw name.
		 * \return Returns the demangled name, or the raw name.
		 **/
		static CSecureWString											DisplayName( const std::string &_sName );

		/**
		 * Gets the color of a state.
		 *
		 * \param _ui32State The state (CPeLoadConfig::MX_STATE).
		 * \return Returns the color.
		 **/
		COLORREF														StateColor( uint32_t _ui32State ) const;

		/**
		 * Gets the color of a mitigation result.
		 *
		 * \param _ui32Status The result (CPeLoadConfig::MX_MITIGATION_STATUS).
		 * \return Returns the color.
		 **/
		COLORREF														MitigationColor( uint32_t _ui32Status ) const;

		/**
		 * Gets the text of a mitigation result with its symbol.
		 *
		 * \param _mMitigation The mitigation.
		 * \return Returns the text.
		 **/
		static CSecureWString											MitigationLabel( const CPeLoadConfig::MX_MITIGATION &_mMitigation );

		/**
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

		/**
		 * Gets the width of the content.
		 *
		 * \return Returns the width in pixels.
		 **/
		int																ContentWidth() const;

		/**
		 * Measures and optionally draws the summary lines under the title (the directory facts, then the security line).
		 *
		 * \param _hDc The device context.
		 * \param _bDraw True to draw.
		 * \return Returns the bottom of the summary in content coordinates.
		 **/
		int																SummaryBottom( HDC _hDc, bool _bDraw ) const;

		/**
		 * Gets the width of a button that shows its text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called after the page scrolls.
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
