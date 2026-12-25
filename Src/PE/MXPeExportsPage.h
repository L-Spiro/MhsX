#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * The Exports page: a summary, a filterable Export Address Table, and an inspector for the selected entry (its details,
	 *	the export directory, and its raw table data).
	 **/
	class CPeExportsPage : public CPeControl {
	public :
		CPeExportsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions offered for the selected entry. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Show the entry on the PE Structure page. */
			MX_A_OPEN_IN_HEX,											/**< Open the target (or the forwarder string) in Deus Hex Machina. */
			MX_A_OPEN_IN_DISASSEMBLER,									/**< Open the target in the disassembler. */
			MX_A_RESOLVE_FORWARDER,										/**< Follow the forwarder to the export it names. */
		};

		/** The kinds of exports. */
		enum MX_KIND : uint32_t {
			MX_K_CODE,													/**< The target is executable code. */
			MX_K_DATA,													/**< The target is data. */
			MX_K_FORWARDED,												/**< The entry holds a forwarder string. */
			MX_K_UNCLASSIFIED,											/**< The target cannot be classified with confidence. */
			MX_K_UNUSED,												/**< The entry is zero. */
		};

		/** The Type filter. */
		enum MX_TYPE_FILTER : uint32_t {
			MX_TF_ALL,													/**< Every entry. */
			MX_TF_CODE,													/**< Code. */
			MX_TF_DATA,													/**< Data. */
			MX_TF_FORWARDED,											/**< Forwarded. */
			MX_TF_UNCLASSIFIED,											/**< Unclassified. */
			MX_TF_UNUSED,												/**< Unused EAT slots. */
		};

		/** The Names filter. */
		enum MX_NAME_FILTER : uint32_t {
			MX_NF_ALL,													/**< Every entry. */
			MX_NF_NAMED,												/**< Entries with at least one name. */
			MX_NF_ORDINAL_ONLY,											/**< Populated entries without a name. */
		};

		/** The ways addresses are shown. */
		enum MX_ADDRESS_MODE : uint32_t {
			MX_AM_RVA,													/**< Relative virtual addresses. */
			MX_AM_PREFERRED_VA,											/**< Virtual addresses at the preferred image base. */
			MX_AM_FILE_OFFSET,											/**< File offsets. */
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,												/**< Export Details. */
			MX_IT_DIRECTORY,											/**< Export Directory. */
			MX_IT_RAW,													/**< Raw Table Data. */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_TYPE													= 300,
			MX_CI_NAMES,
			MX_CI_FILTER,
			MX_CI_DEMANGLE,
			MX_CI_ADDRESSES,
			MX_CI_TABLE,
			MX_CI_STRUCTURE,
			MX_CI_OPEN_IN_HEX,
			MX_CI_THIRD,
			MX_CI_TABS,
			MX_CI_PROPERTIES,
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
		 * Gets the selected entry.
		 *
		 * \return Returns the EAT index of the selected entry, or SIZE_MAX.
		 **/
		size_t															SelectedEntry() const { return m_sSelEntry; }

		/**
		 * Selects an entry, clearing the filters if they hide it.
		 *
		 * \param _sEntry The EAT index of the entry.
		 **/
		void															SelectEntry( size_t _sEntry );

		/**
		 * Records the result of resolving the forwarder of an entry (shown in the inspector).
		 *
		 * \param _sEntry The EAT index of the entry.
		 * \param _swsText The result.
		 **/
		void															SetResolution( size_t _sEntry, const CSecureWString &_swsText );

		/**
		 * Gets the kind of an entry.
		 *
		 * \param _sEntry The EAT index of the entry.
		 * \return Returns the kind (MX_KIND).
		 **/
		uint32_t														Kind( size_t _sEntry ) const;

		/**
		 * Gets the bytes Open in Hex selects for an entry (the first byte of the target, or the forwarder string).
		 *
		 * \param _sEntry The EAT index of the entry.
		 * \param _ui64Offset Receives the file offset.
		 * \param _ui64Size Receives the number of bytes.
		 * \return Returns true if the target is backed by file data.
		 **/
		bool															HexTarget( size_t _sEntry, uint64_t &_ui64Offset, uint64_t &_ui64Size ) const;

		/**
		 * Gets the text for the status bar (the ordinal, kind, and target address of the selected entry).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Builds the page as text (the summary, the entries shown, and the inspector).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Gets the name of a kind.
		 *
		 * \param _ui32Kind The kind (MX_KIND).
		 * \return Returns the name.
		 **/
		static CSecureWString											KindName( uint32_t _ui32Kind );

		/**
		 * Sets the function called when an action button is clicked.
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS) and the EAT index of the entry.
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, size_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called when the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Types.
		/** Information prepared for each entry. */
		struct MX_ENTRY_INFO {
			uint32_t													ui32Kind = MX_K_UNUSED;						/**< The kind (MX_KIND). */
			CSecureWString												swsSection;									/**< The name of the section that holds the target. */
			std::vector<CSecureWString>									vRawNames;									/**< Every name, as stored. */
			std::vector<CSecureWString>									vDemangled;									/**< The demangled form of each name, or an empty string. */
			CSecureWString												swsResolution;								/**< The result of resolving the forwarder. */
		};

		/** The logical columns of the table. */
		enum MX_COLUMN_ID : size_t {
			MX_EC_ORDINAL,												/**< Ordinal. */
			MX_EC_NAME,													/**< Exported Name. */
			MX_EC_TARGET,												/**< Target address. */
			MX_EC_OFFSET,												/**< File Offset. */
			MX_EC_SECTION,												/**< Section. */
			MX_EC_KIND,													/**< Kind. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The Type drop-down. */
		CWidget *														m_pwType = nullptr;
		/** The Names drop-down. */
		CWidget *														m_pwNames = nullptr;
		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The Demangle C++ check box. */
		CWidget *														m_pwDemangle = nullptr;
		/** The Addresses drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The Export Address Table. */
		CPeTable *														m_ptTable = nullptr;
		/** The action buttons (Structure, Open in Hex, and Open in Disassembler or Resolve Forwarder). */
		CWidget *														m_pwButtons[3] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The inspector contents. */
		CPePropertyGrid *												m_ppgProperties = nullptr;
		/** The prepared information of each entry. */
		std::vector<MX_ENTRY_INFO>										m_vInfo;
		/** The Type filter (MX_TYPE_FILTER). */
		uint32_t														m_ui32TypeFilter = MX_TF_ALL;
		/** The Names filter (MX_NAME_FILTER). */
		uint32_t														m_ui32NameFilter = MX_NF_ALL;
		/** The way addresses are shown (MX_ADDRESS_MODE). */
		uint32_t														m_ui32AddressMode = MX_AM_RVA;
		/** True if mangled names are shown demangled. */
		bool															m_bDemangle = true;
		/** The filter text, in lower case. */
		CSecureWString													m_swsFilter;
		/** The selected entry, or SIZE_MAX. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** The logical column (MX_COLUMN_ID) the table is sorted by, or SIZE_MAX for table order. */
		size_t															m_sSortColumn = SIZE_MAX;
		/** True if the table is sorted in descending order. */
		bool															m_bSortDesc = false;
		/** The logical column (MX_COLUMN_ID) of each column currently in the table. */
		std::vector<size_t>												m_vColumnMap;
		/** The number of entries shown. */
		size_t															m_sShown = 0;
		/** The number of populated entries shown. */
		size_t															m_sShownPopulated = 0;
		/** The number of named entries shown. */
		size_t															m_sShownNamed = 0;
		/** The number of ordinal-only entries shown. */
		size_t															m_sShownOrdinal = 0;
		/** The number of forwarded entries shown. */
		size_t															m_sShownForwarded = 0;
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;
		/** The card around the toolbar, in content coordinates. */
		LSW_RECT														m_rToolbarCard = {};
		/** The card around the table, in content coordinates. */
		LSW_RECT														m_rTableCard = {};
		/** The card around the inspector, in content coordinates. */
		LSW_RECT														m_rInspectorCard = {};
		/** The top of the table heading, in content coordinates. */
		int																m_iTableHeadY = 0;
		/** The top of the table footer, in content coordinates. */
		int																m_iTableFootY = 0;
		/** The top of the inspector heading, in content coordinates. */
		int																m_iInspectorHeadY = 0;
		/** The height of the toolbar controls. */
		int																m_iToolbarH = 0;
		/** The positions of the toolbar labels ("Type", "Names", and "Addresses"), in content coordinates. */
		POINT															m_ptLabels[3] = {};
		/** The function called when an action button is clicked. */
		std::function<void ( uint32_t, size_t )>						m_fOnAction;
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
		 * Rebuilds the table from the current filters.
		 **/
		void															Rebuild();

		/**
		 * Fills the inspector for the selected entry and updates the buttons.
		 **/
		void															UpdateInspector();

		/**
		 * Determines whether an entry passes the Type and Names filters and the filter text.
		 *
		 * \param _sEntry The EAT index of the entry.
		 * \return Returns true if the entry is shown.
		 **/
		bool															Shown( size_t _sEntry ) const;

		/**
		 * Gets the primary name shown for an entry.
		 *
		 * \param _sEntry The EAT index of the entry.
		 * \return Returns the first name (raw or demangled), "#n (ordinal-only)", or "(unused slot)".
		 **/
		CSecureWString													ShownName( size_t _sEntry ) const;

		/**
		 * Gets the public ordinal of an entry.
		 *
		 * \param _sEntry The EAT index of the entry.
		 * \return Returns the ordinal base plus the index.
		 **/
		uint64_t														Ordinal( size_t _sEntry ) const;

		/**
		 * Formats an RVA in the selected address format.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the text, or a dash if the address cannot be shown in the selected format.
		 **/
		CSecureWString													AddressText( uint64_t _ui64Rva ) const;

		/**
		 * Formats an RVA as a file offset.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the text, or a dash if the RVA is not backed by file data.
		 **/
		CSecureWString													FileOffsetText( uint64_t _ui64Rva ) const;

		/**
		 * Formats an RVA as a preferred virtual address.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the text.
		 **/
		CSecureWString													PreferredVaText( uint64_t _ui64Rva ) const;

		/**
		 * Gets the RVA of an entry of the Export Address Table.
		 *
		 * \param _sEntry The EAT index.
		 * \return Returns the RVA of the entry itself.
		 **/
		uint64_t														EatEntryRva( size_t _sEntry ) const;

		/**
		 * Formats bytes as space-separated hexadecimal pairs.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sLen The number of bytes.
		 * \param _sMax The most bytes to show (an ellipsis follows if there are more).
		 * \return Returns the text.
		 **/
		static CSecureWString											BytesText( const uint8_t * _pui8Bytes, size_t _sLen, size_t _sMax );

		/**
		 * Gets the color of a kind.
		 *
		 * \param _ui32Kind The kind (MX_KIND).
		 * \return Returns the color.
		 **/
		COLORREF														KindColor( uint32_t _ui32Kind ) const;

		/**
		 * Gets the icon of a kind.
		 *
		 * \param _ui32Kind The kind (MX_KIND).
		 * \return Returns the Segoe MDL2 Assets glyph.
		 **/
		static wchar_t													KindIcon( uint32_t _ui32Kind );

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
		 * Gets the width of a button that shows a given text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Reads the filter text from the edit control.
		 **/
		void															ReadFilter();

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
