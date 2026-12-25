#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <functional>
#include <vector>

namespace mx {

	/**
	 * The Sections page: a map of the file and memory images, a filterable table of the sections, and the details of the selected section.
	 **/
	class CPeSectionsPage : public CPeControl {
	public :
		CPeSectionsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions offered for the selected section. */
		enum MX_ACTIONS : uint32_t {
			MX_A_SHOW_IN_STRUCTURE,										/**< Show the section header on the PE Structure page. */
			MX_A_OPEN_IN_HEX,											/**< Open the raw data of the section in Deus Hex Machina. */
			MX_A_OPEN_IN_DISASSEMBLER,									/**< Open the section in the disassembler. */
		};

		/** The kinds of sections, which decide their colors. */
		enum MX_CATEGORY : uint32_t {
			MX_C_CODE,													/**< Executable code. */
			MX_C_WRITABLE,												/**< Writable data. */
			MX_C_READ_ONLY,												/**< Read-only data. */
			MX_C_METADATA,												/**< Resources, exception data, relocations, and discardable data. */
			MX_C_HEADERS,												/**< Headers and padding. */
			MX_C_TOTAL
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_MAP													= 100,
			MX_CI_FILTER,
			MX_CI_TABLE,
			MX_CI_SHOW_IN_STRUCTURE,
			MX_CI_OPEN_IN_HEX,
			MX_CI_OPEN_IN_DISASSEMBLER,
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
		 * Gets the selected section.
		 *
		 * \return Returns the index of the selected section, or SIZE_MAX if none is selected.
		 **/
		size_t															SelectedSection() const { return m_sSel; }

		/**
		 * Selects a section.
		 *
		 * \param _sIdx The index of the section, or SIZE_MAX to select nothing.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															SetSelectedSection( size_t _sIdx, bool _bNotify );

		/**
		 * Gets the name of a section as UTF-16 (long names are resolved through the COFF string table).
		 *
		 * \param _sIdx The index of the section.
		 * \return Returns the name.
		 **/
		CSecureWString													SectionNameW( size_t _sIdx ) const;

		/**
		 * Builds the page as text (the table of sections and the details of the selected section).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called when an action button is clicked.
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS) and the index of the section.
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, size_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called when the selected section changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }

		/**
		 * Gets the color of a kind of section.
		 *
		 * \param _ui32Category The kind (MX_CATEGORY).
		 * \return Returns the color.
		 **/
		static COLORREF													CategoryColor( uint32_t _ui32Category );

		/**
		 * Gets the name of a kind of section.
		 *
		 * \param _ui32Category The kind (MX_CATEGORY).
		 * \return Returns the name.
		 **/
		static CSecureWString											CategoryName( uint32_t _ui32Category );

		/**
		 * Gets the kind of a section from its characteristics and the PE structures it holds.
		 *
		 * \param _poPe The PE file.
		 * \param _sIdx The index of the section.
		 * \return Returns the kind (MX_CATEGORY).
		 **/
		static uint32_t													Classify( const CPeObject &_poPe, size_t _sIdx );

		/**
		 * Determines whether a section contains an address.
		 *
		 * \param _poPe The PE file.
		 * \param _sIdx The index of the section.
		 * \param _ui32Rva The address (an RVA).
		 * \return Returns true if the address is inside the section in memory.
		 **/
		static bool														SectionContains( const CPeObject &_poPe, size_t _sIdx, uint32_t _ui32Rva );


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The map of the file and memory images. */
		CPeImageMap *													m_pimMap = nullptr;
		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The table of sections. */
		CPeTable *														m_ptTable = nullptr;
		/** The action buttons (Show in Structure, Open in Hex, Open in Disassembler). */
		CWidget *														m_pwButtons[3] = {};
		/** The details of the selected section. */
		CPePropertyGrid *												m_ppgProperties = nullptr;
		/** The kind of each section (MX_CATEGORY). */
		std::vector<uint32_t>											m_vCategories;
		/** The selected section, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The number of sections that match the filter. */
		size_t															m_sShown = 0;
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;
		/** The title of the details card. */
		CSecureWString													m_swsDetailTitle;
		/** The card around the image map, in content coordinates. */
		LSW_RECT														m_rMapCard = {};
		/** The card around the filter and the table, in content coordinates. */
		LSW_RECT														m_rTableCard = {};
		/** The card around the details, in content coordinates. */
		LSW_RECT														m_rDetailCard = {};
		/** The top of the filter edit control, in content coordinates. */
		int																m_iFilterY = 0;
		/** The height of the filter edit control. */
		int																m_iFilterH = 0;
		/** The top of the title of the details card, in content coordinates. */
		int																m_iDetailTitleY = 0;
		/** True if the action buttons are under the title of the details card instead of to its right. */
		bool															m_bButtonsBelow = false;
		/** The function called when an action button is clicked. */
		std::function<void ( uint32_t, size_t )>						m_fOnAction;
		/** The function called when the selected section changes. */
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
		 * Fills the image map.
		 **/
		void															BuildMap();

		/**
		 * Fills the table with the sections that match the filter.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the details of the selected section.
		 **/
		void															UpdateDetails();

		/**
		 * Gets the kind of a section.
		 *
		 * \param _sIdx The index of the section.
		 * \return Returns the kind (MX_CATEGORY).
		 **/
		uint32_t														Category( size_t _sIdx ) const;

		/**
		 * Determines whether a section contains an address.
		 *
		 * \param _sIdx The index of the section.
		 * \param _ui32Rva The address (an RVA).
		 * \return Returns true if the address is inside the section in memory.
		 **/
		bool															Contains( size_t _sIdx, uint32_t _ui32Rva ) const;

		/**
		 * Describes what a section holds.
		 *
		 * \param _sIdx The index of the section.
		 * \return Returns the description.
		 **/
		CSecureWString													Purpose( size_t _sIdx ) const;

		/**
		 * Gets the permissions of a section as "RWX" (with '-' for each missing permission).
		 *
		 * \param _ui32Characteristics The characteristics of the section.
		 * \return Returns the text.
		 **/
		static CSecureWString											PermissionLetters( uint32_t _ui32Characteristics );

		/**
		 * Gets the permissions of a section as words.
		 *
		 * \param _ui32Characteristics The characteristics of the section.
		 * \return Returns the text.
		 **/
		static CSecureWString											PermissionWords( uint32_t _ui32Characteristics );

		/**
		 * Gets the characteristics of a section as hexadecimal followed by the names of the flags.
		 *
		 * \param _ui32Characteristics The characteristics of the section.
		 * \return Returns the text.
		 **/
		static CSecureWString											CharacteristicsText( uint32_t _ui32Characteristics );

		/**
		 * Formats a size as a short size followed by the hexadecimal size ("138.3 KiB (0x00022958)").
		 *
		 * \param _ui64Size The size.
		 * \return Returns the text.
		 **/
		static CSecureWString											SizeAndHex( uint64_t _ui64Size );

		/**
		 * Formats a range as "first - last" in hexadecimal.
		 *
		 * \param _ui64Start The first address.
		 * \param _ui64Size The size of the range (must not be 0).
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text.
		 **/
		static CSecureWString											RangeText( uint64_t _ui64Start, uint64_t _ui64Size, uint32_t _ui32Digits );

		/**
		 * Rounds a value up to a multiple of an alignment.
		 *
		 * \param _ui64Value The value.
		 * \param _ui64Align The alignment (0 or 1 leaves the value unchanged).
		 * \return Returns the aligned value.
		 **/
		static uint64_t													AlignUp( uint64_t _ui64Value, uint64_t _ui64Align );

		/**
		 * Gets the width of the content area.
		 *
		 * \return Returns the width of the content area.
		 **/
		int																ContentWidth() const;

		/**
		 * Gets the height of the title and subtitle.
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
