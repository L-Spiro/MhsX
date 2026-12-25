#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * The Imports page: a summary, a filterable module browser, the imported functions of the selected module, and an
	 *	inspector for the selected function (its details, its descriptor, and its raw thunk data).
	 **/
	class CPeImportsPage : public CPeControl {
	public :
		CPeImportsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions offered for the selected function. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Show the import descriptor on the PE Structure page. */
			MX_A_OPEN_IAT_IN_HEX,										/**< Open the IAT entry in Deus Hex Machina. */
			MX_A_FIND_REFERENCES,										/**< Search the disassembly for references to the IAT entry. */
		};

		/** The kinds of imports shown. */
		enum MX_TYPE_FILTER : uint32_t {
			MX_TF_ALL,													/**< Normal and delay-loaded imports. */
			MX_TF_NORMAL,												/**< Imports from the import directory. */
			MX_TF_DELAY,												/**< Imports from the delay-load import directory. */
		};

		/** The ways addresses are shown. */
		enum MX_ADDRESS_MODE : uint32_t {
			MX_AM_RVA,													/**< Relative virtual addresses. */
			MX_AM_PREFERRED_VA,											/**< Virtual addresses at the preferred image base. */
			MX_AM_FILE_OFFSET,											/**< File offsets. */
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,												/**< Function Details. */
			MX_IT_DESCRIPTOR,											/**< Import Descriptor. */
			MX_IT_RAW,													/**< Raw Thunk Data. */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_TYPE													= 200,
			MX_CI_FILTER,
			MX_CI_DEMANGLE,
			MX_CI_ADDRESSES,
			MX_CI_MODULES,
			MX_CI_FUNCTIONS,
			MX_CI_STRUCTURE,
			MX_CI_OPEN_IAT,
			MX_CI_FIND_REFS,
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
		 * Gets the selected function.
		 *
		 * \return Returns the index of the selected function in CPeObject::ImportFunctions(), or SIZE_MAX.
		 **/
		size_t															SelectedFunction() const { return m_sSelFunction; }

		/**
		 * Selects a module in the module list, clearing the filters if they hide it.
		 *
		 * \param _sModule The index of the module in CPeObject::ImportModules().
		 * \return Returns true if the module exists.
		 **/
		bool															SelectModule( size_t _sModule );

		/**
		 * Selects a function, selecting its module and clearing the filters if they hide it.
		 *
		 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
		 * \return Returns true if the function exists.
		 **/
		bool															SelectFunction( size_t _sFunction );

		/**
		 * Gets the text for the status bar (the selected module and the address of the selected IAT entry).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Builds the page as text (the summary, the functions shown, and the inspector).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Gets the file offset of the IAT entry of a function.
		 *
		 * \param _sFunction The index of the function.
		 * \param _ui64Offset Receives the file offset.
		 * \return Returns true if the entry is backed by file data.
		 **/
		bool															IatFileOffset( size_t _sFunction, uint64_t &_ui64Offset ) const;

		/**
		 * Gets the size of a thunk.
		 *
		 * \return Returns 8 for PE32+ and 4 for PE32.
		 **/
		uint32_t														ThunkWidth() const { return (m_ppoPeObject && m_ppoPeObject->Is64()) ? 8 : 4; }

		/**
		 * Sets the function called when an action button is clicked.
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS) and the index of the function.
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
		/** Text prepared for each function. */
		struct MX_FUNC_TEXT {
			CSecureWString												swsRaw;										/**< The name as stored, "#n (ordinal)", or the bound address. */
			CSecureWString												swsDemangled;								/**< The demangled name, or empty if the name is not mangled. */
		};

		/** The logical columns of the function table. */
		enum MX_FUNC_COLUMN : size_t {
			MX_FC_INDEX,												/**< #. */
			MX_FC_NAME,													/**< Imported Function. */
			MX_FC_MODULE,												/**< Module. */
			MX_FC_HINT,													/**< Hint / Ord. */
			MX_FC_LOOKUP,												/**< ILT / INT. */
			MX_FC_ADDRESS,												/**< IAT. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The Type drop-down. */
		CWidget *														m_pwType = nullptr;
		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The Demangle C++ check box. */
		CWidget *														m_pwDemangle = nullptr;
		/** The Addresses drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The module browser. */
		CPeTable *														m_ptModules = nullptr;
		/** The function table. */
		CPeTable *														m_ptFunctions = nullptr;
		/** The action buttons (Structure, Open IAT in Hex, Find References). */
		CWidget *														m_pwButtons[3] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The inspector contents. */
		CPePropertyGrid *												m_ppgProperties = nullptr;
		/** The prepared text of each function. */
		std::vector<MX_FUNC_TEXT>										m_vFuncText;
		/** The display name of each module. */
		std::vector<CSecureWString>										m_vModuleNames;
		/** The kinds of imports shown (MX_TYPE_FILTER). */
		uint32_t														m_ui32TypeFilter = MX_TF_ALL;
		/** The way addresses are shown (MX_ADDRESS_MODE). */
		uint32_t														m_ui32AddressMode = MX_AM_RVA;
		/** True if mangled names are shown demangled. */
		bool															m_bDemangle = true;
		/** The filter text, in lower case. */
		CSecureWString													m_swsFilter;
		/** The selected module, or SIZE_MAX for All Modules. */
		size_t															m_sSelModule = SIZE_MAX;
		/** The selected function, or SIZE_MAX. */
		size_t															m_sSelFunction = SIZE_MAX;
		/** The logical column (MX_FUNC_COLUMN) the function table is sorted by, or SIZE_MAX for the original order. */
		size_t															m_sSortColumn = SIZE_MAX;
		/** True if the function table is sorted in descending order. */
		bool															m_bSortDesc = false;
		/** The logical column (MX_FUNC_COLUMN) of each column currently in the function table. */
		std::vector<size_t>												m_vColumnMap;
		/** The number of functions shown. */
		size_t															m_sShown = 0;
		/** The number of functions shown that are imported by name. */
		size_t															m_sShownNamed = 0;
		/** The number of functions shown that are imported by ordinal. */
		size_t															m_sShownOrdinal = 0;
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;
		/** The card around the toolbar, in content coordinates. */
		LSW_RECT														m_rToolbarCard = {};
		/** The card around the module browser and the function table, in content coordinates. */
		LSW_RECT														m_rMainCard = {};
		/** The card around the inspector, in content coordinates. */
		LSW_RECT														m_rInspectorCard = {};
		/** The right edge of the module browser, in content coordinates. */
		int																m_iSplitX = 0;
		/** The top of the panel headers, in content coordinates. */
		int																m_iPanelHeadY = 0;
		/** The top of the panel footers, in content coordinates. */
		int																m_iPanelFootY = 0;
		/** The top of the inspector heading, in content coordinates. */
		int																m_iInspectorHeadY = 0;
		/** The top of the toolbar controls, in content coordinates. */
		int																m_iToolbarY = 0;
		/** The height of the toolbar controls. */
		int																m_iToolbarH = 0;
		/** The horizontal positions of the toolbar labels ("Type" and "Addresses"), in content coordinates. */
		int																m_iLabelX[2] = {};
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
		 * Rebuilds the module browser and the function table from the current filters.
		 **/
		void															Rebuild();

		/**
		 * Rebuilds the function table.
		 **/
		void															RebuildFunctions();

		/**
		 * Fills the inspector for the selected function and updates the buttons.
		 **/
		void															UpdateInspector();

		/**
		 * Determines whether a module passes the Type filter.
		 *
		 * \param _sModule The index of the module.
		 * \return Returns true if the module's kind is shown.
		 **/
		bool															TypeShown( size_t _sModule ) const;

		/**
		 * Determines whether a function matches the filter text.
		 *
		 * \param _sFunction The index of the function.
		 * \return Returns true if the function matches (or there is no filter text).
		 **/
		bool															Matches( size_t _sFunction ) const;

		/**
		 * Gets the name shown for a function.
		 *
		 * \param _sFunction The index of the function.
		 * \return Returns the raw or demangled name, "#n (ordinal)", or the bound address.
		 **/
		CSecureWString													ShownName( size_t _sFunction ) const;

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
		 * Formats a thunk value in hexadecimal with the thunk's width.
		 *
		 * \param _ui64Value The value.
		 * \return Returns the text.
		 **/
		CSecureWString													ThunkText( uint64_t _ui64Value ) const;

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
		 * Describes where the selected function's target address comes from.
		 *
		 * \param _sFunction The index of the function.
		 * \return Returns the text.
		 **/
		CSecureWString													TargetText( size_t _sFunction ) const;

		/**
		 * Gets the name of the module the filters and selection refer to.
		 *
		 * \return Returns the name of the selected module, or "All modules".
		 **/
		CSecureWString													SelectedModuleName() const;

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
