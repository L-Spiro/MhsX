#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeRelocations.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeRelocationDiagram
	 * \brief Draws the rebase calculation of a fixup or the raw bytes of its block header, record, and target.
	 **/
	class CPeRelocationDiagram : public CPeControl {
	public :
		CPeRelocationDiagram( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** What is drawn. */
		enum MX_MODE : uint32_t {
			MX_M_CALCULATION,											/**< The rebase calculation card. */
			MX_M_RAW,													/**< The block header, Type/Offset record, and target bytes. */
		};


		// == Types.
		/** The data to draw. */
		struct MX_DATA {
			bool														bValid = false;								/**< True if an entry is selected. */
			bool														bSkipped = false;							/**< True for ABSOLUTE slots. */
			bool														bApplied = false;							/**< True if the simulation produced a value. */
			CSecureWString												swsMessage;									/**< Shown when there is no calculation or no target. */
			CSecureWString												swsOriginal;								/**< The original value. */
			CSecureWString												swsDelta;									/**< The delta applied to the field. */
			CSecureWString												swsRebased;									/**< The rebased value. */
			CSecureWString												swsOriginalLabel;							/**< The label of the original value. */
			CSecureWString												swsRebasedLabel;							/**< The label of the rebased value. */
			uint8_t														ui8Header[8] = {};							/**< The block header. */
			uint32_t													ui32PageRva = 0;							/**< The page RVA. */
			uint32_t													ui32SizeOfBlock = 0;						/**< SizeOfBlock. */
			uint16_t													ui16Word = 0;								/**< The Type/Offset word. */
			bool														bParameter = false;							/**< True if ui16Parameter is valid. */
			uint16_t													ui16Parameter = 0;							/**< The HIGHADJ parameter slot. */
			CSecureWString												swsTypeName;								/**< The type name. */
			uint32_t													ui32Width = 0;								/**< The bytes patched. */
			uint8_t														ui8Original[8] = {};						/**< The original field. */
			uint8_t														ui8Rebased[8] = {};							/**< The rebased field. */
			CSecureWString												swsOriginalWhere;							/**< Where the original field is. */
			CSecureWString												swsRebasedWhere;							/**< Where the rebased field is. */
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
		int																PreferredHeight( int _iWidth ) const;


	protected :
		// == Members.
		/** The mode. */
		uint32_t														m_ui32Mode = MX_M_CALCULATION;
		/** The data. */
		MX_DATA															m_dData;


		// == Functions.
		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Draws a row of byte chips.
		 *
		 * \param _hDc The device context.
		 * \param _iX The left edge.
		 * \param _iY The top edge.
		 * \param _pui8Bytes The bytes.
		 * \param _sCount The number of bytes.
		 * \param _pui8Compare Bytes to compare with (changed bytes are highlighted), or nullptr.
		 * \return Returns the right edge.
		 **/
		int																DrawChips( HDC _hDc, int _iX, int _iY, const uint8_t * _pui8Bytes, size_t _sCount, const uint8_t * _pui8Compare ) const;

		/**
		 * Lays out and optionally draws the content.
		 *
		 * \param _hDc The device context, or NULL to measure only.
		 * \param _iWidth The width.
		 * \return Returns the height of the content.
		 **/
		int																Render( HDC _hDc, int _iWidth ) const;

		/**
		 * Gets the size of a byte chip.
		 *
		 * \return Returns the width and height of a chip in pixels.
		 **/
		static int														ChipSize();
	};

	/**
	 * Class CPeRelocationsPage
	 * \brief The Relocations page: the base relocation blocks and fixups, a rebase simulator, and an inspector.
	 **/
	class CPeRelocationsPage : public CPeControl {
	public :
		CPeRelocationsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Show the block on the PE Structure page (the offset is the lParam of its item). */
			MX_A_RECORD_IN_HEX,											/**< Select the Type/Offset record in Deus Hex Machina. */
			MX_A_TARGET_IN_HEX,											/**< Select the patched field in Deus Hex Machina. */
			MX_A_FOLLOW_DATA,											/**< Show the data the field points to. */
			MX_A_FOLLOW_CODE,											/**< Show the code the field points to. */
		};

		/** How target addresses are shown. */
		enum MX_ADDRESS_MODES : uint32_t {
			MX_AM_RVA,													/**< RVA. */
			MX_AM_PREFERRED_VA,											/**< VA at the preferred base. */
			MX_AM_SIMULATED_VA,											/**< VA at the simulated base. */
			MX_AM_FILE_OFFSET,											/**< File offset. */
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_FIXUP,												/**< Fixup Details. */
			MX_IT_BLOCK,												/**< Block Header. */
			MX_IT_RAW,													/**< Raw Bytes. */
			MX_IT_VALIDATION,											/**< Validation. */
		};

		/** The most entry rows shown at once. */
		static constexpr size_t											MX_MAX_ROWS = 200000;

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_SIM_BASE												= 700,
			MX_CI_SIMULATE,
			MX_CI_RESET,
			MX_CI_TYPE,
			MX_CI_FILTER,
			MX_CI_ADDRESSES,
			MX_CI_BLOCKS,
			MX_CI_ENTRIES,
			MX_CI_STRUCTURE,
			MX_CI_RECORD_IN_HEX,
			MX_CI_TARGET_IN_HEX,
			MX_CI_FOLLOW_POINTER,
			MX_CI_TABS,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_DIAGRAM,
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
		 * Gets the number of actionable fixups.
		 *
		 * \return Returns the number of fixups.
		 **/
		size_t															FixupCount() const { return m_rRelocs.ActionableCount(); }

		/**
		 * Finds the entry that patches an RVA.
		 *
		 * \param _ui64Rva The RVA of a byte in the patched field.
		 * \return Returns the index of the entry, or SIZE_MAX.
		 **/
		size_t															FindTarget( uint64_t _ui64Rva ) const;

		/**
		 * Selects the entry that patches an RVA, clearing the filters if they hide it.
		 *
		 * \param _ui64Rva The RVA of a byte in the patched field.
		 * \return Returns true if an entry patches the RVA.
		 **/
		bool															SelectTarget( uint64_t _ui64Rva );

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selected entry.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the text for the edit-state part of the status bar.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													EditStateText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary, the blocks, and the shown entries.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, file offset, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The relocations. */
		CPeRelocations													m_rRelocs;
		/** The selected block (SIZE_MAX for all blocks). */
		size_t															m_sSelBlock = SIZE_MAX;
		/** The selected entry. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** The type filter (0xFFFFFFFF for all). */
		uint32_t														m_ui32TypeFilter = 0xFFFFFFFF;
		/** The types in the type drop-down. */
		std::vector<uint8_t>											m_vTypeChoices;
		/** The lowercase text filter. */
		CSecureWString													m_swsFilter;
		/** How target addresses are shown (MX_ADDRESS_MODES). */
		uint32_t														m_ui32AddressMode = MX_AM_RVA;
		/** The address mode the entry columns were built for. */
		uint32_t														m_ui32ColumnsMode = 0xFFFFFFFF;
		/** Matching entries per block (built by ApplyFilter()). */
		std::vector<size_t>												m_vBlockMatches;
		/** Matching actionable entries per block. */
		std::vector<size_t>												m_vBlockFixups;
		/** The blocks shown. */
		size_t															m_sBlocksShown = 0;
		/** The entries shown in the table. */
		std::vector<size_t>												m_vShown;
		/** The matching entries (including those beyond MX_MAX_ROWS). */
		size_t															m_sMatching = 0;
		/** Actionable entries in the table. */
		size_t															m_sShownFixups = 0;
		/** ABSOLUTE slots in the table. */
		size_t															m_sShownAbsolute = 0;
		/** The text of the simulated-base edit control after the last simulation. */
		CSecureWString													m_swsSimText;
		/** The simulator message. */
		CSecureWString													m_swsSimError;
		/** The subtitle. */
		CSecureWString													m_swsSubtitle;

		/** The simulated-base edit control. */
		CWidget *														m_pwSimBase = nullptr;
		/** The Simulate button. */
		CWidget *														m_pwSimulate = nullptr;
		/** The Reset button. */
		CWidget *														m_pwReset = nullptr;
		/** The type drop-down. */
		CWidget *														m_pwType = nullptr;
		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The address drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The block browser. */
		CPeTable *														m_ptBlocks = nullptr;
		/** The entry table. */
		CPeTable *														m_ptEntries = nullptr;
		/** The inspector buttons (Structure, Record in Hex, Target in Hex, Follow Pointer). */
		CWidget *														m_pwButtons[4] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The left property grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The right property grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** The diagram. */
		CPeRelocationDiagram *											m_prdDiagram = nullptr;
		/** The validation table. */
		CPeTable *														m_ptChecks = nullptr;

		/** The summary card (when there is no directory). */
		LSW_RECT														m_rEmptyCard = {};
		/** The simulator card. */
		LSW_RECT														m_rSimCard = {};
		/** The toolbar card. */
		LSW_RECT														m_rToolbarCard = {};
		/** The body card. */
		LSW_RECT														m_rBodyCard = {};
		/** The inspector card. */
		LSW_RECT														m_rInspectorCard = {};
		/** The block pane (inside the body card). */
		LSW_RECT														m_rBlockPane = {};
		/** The entry pane (inside the body card). */
		LSW_RECT														m_rEntryPane = {};
		/** True if the panes are stacked. */
		bool															m_bStacked = false;
		/** Label positions of the simulator (preferred, simulated, delta) and toolbar (type, addresses). */
		POINT															m_ptLabels[5] = {};
		/** The top of the simulator results line. */
		int																m_iSimResultY = 0;
		/** The top of the pane headers. */
		int																m_iPaneHeadH = 0;
		/** The height of the pane footers. */
		int																m_iPaneFootH = 0;
		/** The top of the inspector header line. */
		int																m_iInspectorHeadY = 0;
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;
		/** The left edge of the right column of the inspector. */
		int																m_iRightColumnX = 0;

		/** The function called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** The function called after the selection changes. */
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
		 * Applies the filters and fills both tables.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the block browser from m_vBlockMatches.
		 **/
		void															FillBlocks();

		/**
		 * Fills the entry table from m_vShown.
		 **/
		void															FillEntries();

		/**
		 * Fills the inspector for the selected entry.
		 **/
		void															UpdateInspector();

		/**
		 * Enables the inspector buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Selects a block.
		 *
		 * \param _sBlock The block, or SIZE_MAX for all blocks.
		 **/
		void															SelectBlock( size_t _sBlock );

		/**
		 * Runs the simulation with the base in the edit control.
		 **/
		void															RunSimulation();

		/**
		 * Determines whether an entry passes the type and text filters.
		 *
		 * \param _sEntry The entry.
		 * \return Returns true if the entry matches.
		 **/
		bool															Matches( size_t _sEntry ) const;

		/**
		 * Formats the target address of an entry for the current address mode.
		 *
		 * \param _eEntry The entry.
		 * \return Returns the address, or a dash.
		 **/
		CSecureWString													TargetText( const CPeRelocations::MX_ENTRY &_eEntry ) const;

		/**
		 * Formats a value of an entry.
		 *
		 * \param _eEntry The entry.
		 * \param _bRebased True for the rebased value.
		 * \return Returns the value, or a dash.
		 **/
		CSecureWString													ValueText( const CPeRelocations::MX_ENTRY &_eEntry, bool _bRebased ) const;

		/**
		 * Formats the delta with its sign.
		 *
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the delta (such as +0x107D0000).
		 **/
		CSecureWString													DeltaText( uint32_t _ui32Digits ) const;

		/**
		 * Gets the name of a section for an RVA, including "headers".
		 *
		 * \param _sSection The section index.
		 * \param _ui64Rva The RVA.
		 * \return Returns the name, or a dash.
		 **/
		CSecureWString													SectionText( size_t _sSection, uint64_t _ui64Rva ) const;

		/**
		 * Gets the number of hex digits for virtual addresses.
		 *
		 * \return Returns 16 for PE32+ and 8 for PE32.
		 **/
		uint32_t														VaDigits() const { return m_rRelocs.Is64() ? 16 : 8; }

		/**
		 * Parses a hexadecimal address.
		 *
		 * \param _wsText The text (an optional 0x prefix or h suffix; spaces, underscores, and apostrophes are ignored).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the text is a hexadecimal number of at most 16 digits.
		 **/
		static bool														ParseHex( const std::wstring &_wsText, uint64_t &_ui64Value );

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
		 * Gets the top of the first card.
		 *
		 * \return Returns the top in content coordinates.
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
		 * Gets the color of a check result.
		 *
		 * \param _ui32Result The result (CPeRelocations::MX_RESULT).
		 * \return Returns the color.
		 **/
		COLORREF														ResultColor( uint32_t _ui32Result ) const;

		/**
		 * Gets the name of a check result.
		 *
		 * \param _ui32Result The result (CPeRelocations::MX_RESULT).
		 * \return Returns the name.
		 **/
		static CSecureWString											ResultName( uint32_t _ui32Result );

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
