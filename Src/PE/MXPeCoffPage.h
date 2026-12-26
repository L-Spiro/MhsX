#pragma once

#include "MXPeCoff.h"
#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeCoffPage
	 * \brief The COFF Inspector page: the COFF file header and characteristics, the COFF symbol table with decoded auxiliary records,
	 *	the string table and long section names, the deprecated COFF relocations and line numbers, and findings.
	 **/
	class CPeCoffPage : public CPeControl {
	public :
		CPeCoffPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_SECTION,												/**< Show a section on the Sections page (index). */
			MX_A_ADDRESS,												/**< Convert an RVA on the Address Converter page (RVA). */
		};

		/** The tabs. */
		enum MX_TABS : size_t {
			MX_T_HEADER,
			MX_T_SYMBOLS,
			MX_T_STRINGS,
			MX_T_SECTION_NAMES,
			MX_T_RELOCATIONS,
			MX_T_FINDINGS,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_TABS													= 900,
			MX_CI_HEADER,
			MX_CI_FLAGS,
			MX_CI_KIND,
			MX_CI_FIND,
			MX_CI_DEMANGLE,
			MX_CI_SYMBOLS,
			MX_CI_SYMBOL,
			MX_CI_RECORD_HEX,
			MX_CI_ADDRESS_HEX,
			MX_CI_CONVERT,
			MX_CI_SECTION,
			MX_CI_REFERENCE,
			MX_CI_STRINGS,
			MX_CI_NAMES,
			MX_CI_RELOC_SUMMARY,
			MX_CI_RELOCS,
			MX_CI_FINDINGS,
		};


		// == Functions.
		/**
		 * Sets the PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was prepared.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Gets the decoded COFF data.
		 *
		 * \return Returns the decoder.
		 **/
		const CPeCoff &													Coff() const { return m_cCoff; }

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns the tab and the selection.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the header, flags, symbols, strings, section names, relocations, and findings.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Types.
		/** A label drawn by the page. */
		struct MX_LABEL {
			int															iX = 0;										/**< The left (content coordinates). */
			int															iY = 0;										/**< The top. */
			int															iW = 0;										/**< The width. */
			int															iH = 0;										/**< The height. */
			CSecureWString												swsText;									/**< The text. */
			COLORREF													crColor = CLR_INVALID;						/**< The color (CLR_INVALID for the subtle color). */
			MX_FONTS													fFont = MX_F_SMALL;							/**< The font. */
			UINT														uiFormat = 0;								/**< Extra DrawText() flags (0 for a single left-aligned line). */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The decoded COFF data. */
		CPeCoff															m_cCoff;
		/** The shown symbols (positions in Symbols()). */
		std::vector<size_t>												m_vShown;
		/** The selected symbol, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The kind filter (CPeCoff::MX_SYMBOL_KIND, or MX_SK_TOTAL for all). */
		uint32_t														m_ui32Kind = CPeCoff::MX_SK_TOTAL;
		/** The find text (lower case). */
		std::wstring													m_wsFind;
		/** True to show demangled names. */
		bool															m_bDemangle = true;
		/** The labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** The card. */
		LSW_RECT														m_rCard = {};
		/** True while controls are being filled. */
		bool															m_bUpdating = false;

		/** The tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The header fields. */
		CPePropertyGrid *												m_ppgHeader = nullptr;
		/** The characteristics flags. */
		CPeTable *														m_ptFlags = nullptr;
		/** The kind filter. */
		CWidget *														m_pwKind = nullptr;
		/** The find box. */
		CWidget *														m_pwFind = nullptr;
		/** Demangle names. */
		CWidget *														m_pwDemangle = nullptr;
		/** The symbols. */
		CPeTable *														m_ptSymbols = nullptr;
		/** The selected symbol. */
		CPePropertyGrid *												m_ppgSymbol = nullptr;
		/** Open Record in Hex, Open Address in Hex, Convert Address, Go to Section, and Go to Referenced Symbol. */
		CWidget *														m_pwSymButtons[5] = {};
		/** The string table. */
		CPeTable *														m_ptStrings = nullptr;
		/** The section names. */
		CPeTable *														m_ptNames = nullptr;
		/** The per-section relocation and line-number fields. */
		CPeTable *														m_ptRelocSummary = nullptr;
		/** The relocations and line numbers. */
		CPeTable *														m_ptRelocs = nullptr;
		/** The findings. */
		CPeTable *														m_ptFindings = nullptr;

		/** Called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** Called after the selection changes. */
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
		 * Fills every tab.
		 **/
		void															FillAll();

		/**
		 * Applies the filters and fills the symbols table.
		 **/
		void															FillSymbols();

		/**
		 * Fills the details of the selected symbol.
		 **/
		void															UpdateSymbol();

		/**
		 * Selects a symbol.
		 *
		 * \param _sSymbol The position in Symbols(), or SIZE_MAX.
		 * \param _bShow If true, the filters are cleared when the symbol is hidden, and the Symbols tab is shown.
		 **/
		void															SelectSymbol( size_t _sSymbol, bool _bShow );

		/**
		 * Gets the symbol table index a symbol refers to.
		 *
		 * \param _sSymbol The position in Symbols().
		 * \return Returns the index, or UINT32_MAX.
		 **/
		uint32_t														Reference( size_t _sSymbol ) const;

		/**
		 * Gets the displayed name of a symbol.
		 *
		 * \param _sName The name.
		 * \param _bDemangle True to demangle C++ names.
		 * \return Returns the name.
		 **/
		static CSecureWString											DisplayName( const std::string &_sName, bool _bDemangle );

		/**
		 * Gets a symbol name by table index.
		 *
		 * \param _ui32Index The index.
		 * \return Returns the name, or the index.
		 **/
		CSecureWString													SymbolNameAt( uint32_t _ui32Index ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section (0-based).
		 * \return Returns the resolved name.
		 **/
		CSecureWString													SectionLabel( size_t _sSection ) const;

		/**
		 * Selects bytes in Deus Hex Machina.
		 *
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The number of bytes.
		 **/
		void															OpenHex( uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Shows a context menu for a table.
		 *
		 * \param _ptTable The table.
		 * \param _iX The screen X (-1 for the keyboard).
		 * \param _iY The screen Y (-1 for the keyboard).
		 * \return Returns true if the menu was handled.
		 **/
		bool															TableMenu( CPeTable * _ptTable, INT _iX, INT _iY );

		/**
		 * Enables the symbol buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Gets the width of the content.
		 *
		 * \return Returns the width in pixels.
		 **/
		int																ContentWidth() const;

		/**
		 * Measures and optionally draws the summary under the title.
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
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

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
		 * WM_KEYDOWN.
		 **/
		virtual LSW_HANDLED												KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
