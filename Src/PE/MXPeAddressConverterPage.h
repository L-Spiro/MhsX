#pragma once

#include "MXPeAddressMap.h"
#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeAddressConverterPage
	 * \brief The Address Converter page: converts file offsets, RVAs, and virtual addresses (including expressions with section, export,
	 *	and header symbols), shows where an address lies and what is there, keeps a history, converts pasted lists, and shows the
	 *	section map the conversions use.
	 **/
	class CPeAddressConverterPage : public CPeControl {
	public :
		CPeAddressConverterPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeAddressConverterPage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_SECTION,												/**< Show a section on the Sections page (index). */
			MX_A_STRUCTURE,												/**< Select a header field on the PE Structure page (file offset). */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_MODE													= 900,
			MX_CI_INPUT,
			MX_CI_BASE,
			MX_CI_CONVERT,
			MX_CI_PASTE,
			MX_CI_DETAILS,
			MX_CI_OPEN_HEX,
			MX_CI_SECTION,
			MX_CI_STRUCTURE,
			MX_CI_COPY,
			MX_CI_HISTORY,
			MX_CI_CLEAR,
			MX_CI_SECTIONS,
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
		 * Converts an address as if it had been typed, and adds it to the history.
		 *
		 * \param _ui8Kind The kind (CPeAddressMap::MX_KIND; not MX_K_AUTO).
		 * \param _ui64Value The address.
		 **/
		void															ConvertAddress( uint8_t _ui8Kind, uint64_t _ui64Value );

		/**
		 * Moves the keyboard focus to the address box and selects its text.
		 **/
		void															FocusInput();

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns the current conversion.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the current conversion, the history, and the section map.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the conversion changes.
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

		/** One of the three address tiles. */
		struct MX_TILE {
			LSW_RECT													rRect;										/**< The tile (content coordinates). */
			uint8_t														ui8Kind = CPeAddressMap::MX_K_OFFSET;		/**< The kind shown. */
		};

		/** A conversion in the history. */
		struct MX_HISTORY {
			std::wstring												wsInput;									/**< What was typed. */
			bool														bOk = false;								/**< True if the input was parsed. */
			std::wstring												wsError;									/**< Why it was not parsed. */
			CPeAddressMap::MX_RESULT									rResult;									/**< The conversion. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The address map. */
		CPeAddressMap													m_amMap;
		/** The current conversion. */
		CPeAddressMap::MX_RESULT										m_rCur;
		/** True if m_rCur is valid. */
		bool															m_bCur = false;
		/** Why the input could not be converted. */
		std::wstring													m_wsError;
		/** The kind of input selected (CPeAddressMap::MX_KIND). */
		uint8_t															m_ui8Mode = CPeAddressMap::MX_K_AUTO;
		/** True if plain numbers are hexadecimal. */
		bool															m_bHex = true;
		/** The history, newest first. */
		std::vector<MX_HISTORY>											m_vHistory;
		/** The bytes at the file offset. */
		std::vector<uint8_t>											m_vBytes;
		/** The message under the history. */
		CSecureWString													m_swsMessage;
		/** True if m_swsMessage is an error. */
		bool															m_bMessageError = false;
		/** The labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** The address tiles. */
		std::vector<MX_TILE>											m_vTiles;
		/** The hovered tile, or SIZE_MAX. */
		size_t															m_sHoverTile = SIZE_MAX;
		/** True while controls are being filled. */
		bool															m_bUpdating = false;

		/** The kind of input. */
		CWidget *														m_pwMode = nullptr;
		/** The address box. */
		CWidget *														m_pwInput = nullptr;
		/** Hexadecimal or decimal. */
		CWidget *														m_pwBase = nullptr;
		/** Add to History. */
		CWidget *														m_pwConvert = nullptr;
		/** Convert Pasted List. */
		CWidget *														m_pwPaste = nullptr;
		/** The details of the conversion. */
		CPePropertyGrid *												m_ppgDetails = nullptr;
		/** Open in Hex, Go to Section, Go to Structure, and Copy. */
		CWidget *														m_pwButtons[4] = {};
		/** The history. */
		CPeTable *														m_ptHistory = nullptr;
		/** Clear History. */
		CWidget *														m_pwClear = nullptr;
		/** The section map. */
		CPeTable *														m_ptSections = nullptr;

		/** The input card. */
		LSW_RECT														m_rInputCard = {};
		/** The result card. */
		LSW_RECT														m_rResultCard = {};
		/** The history card. */
		LSW_RECT														m_rHistoryCard = {};
		/** The section-map card. */
		LSW_RECT														m_rSectionCard = {};
		/** The location chip (content coordinates; empty when hidden). */
		LSW_RECT														m_rChip = {};

		/** Called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** Called after the conversion changes. */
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
		 * Converts the text in the address box.
		 **/
		void															Reconvert();

		/**
		 * Adds the current input to the history.
		 **/
		void															AddToHistory();

		/**
		 * Converts each address listed on the clipboard and adds them to the history.
		 **/
		void															ConvertClipboard();

		/**
		 * Fills the details of the current conversion.
		 **/
		void															UpdateDetails();

		/**
		 * Fills the history table.
		 **/
		void															FillHistory();

		/**
		 * Fills the section-map table.
		 **/
		void															FillSections();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Sets the address box.
		 *
		 * \param _wsText The text.
		 **/
		void															SetInputText( const std::wstring &_wsText );

		/**
		 * Opens the file offset of a conversion in Deus Hex Machina.
		 *
		 * \param _rRes The conversion.
		 **/
		void															OpenInHex( const CPeAddressMap::MX_RESULT &_rRes );

		/**
		 * Shows the section of a conversion on the Sections page.
		 *
		 * \param _rRes The conversion.
		 **/
		void															GoToSection( const CPeAddressMap::MX_RESULT &_rRes );

		/**
		 * Shows the history table's context menu.
		 *
		 * \param _iX The screen X (-1 for the keyboard).
		 * \param _iY The screen Y (-1 for the keyboard).
		 * \return Returns true if the menu was handled.
		 **/
		bool															HistoryMenu( INT _iX, INT _iY );

		/**
		 * Gets the selected history entries.
		 *
		 * \return Returns the indices, in display order.
		 **/
		std::vector<size_t>												SelectedHistory() const;

		/**
		 * Formats history entries as tab-separated text.
		 *
		 * \param _vEntries The entries.
		 * \return Returns the header line and one line per entry.
		 **/
		CSecureWString													HistoryText( const std::vector<size_t> &_vEntries ) const;

		/**
		 * Gets the short location of a conversion.
		 *
		 * \param _rRes The conversion.
		 * \return Returns the section or region.
		 **/
		std::wstring													ShortLocation( const CPeAddressMap::MX_RESULT &_rRes ) const;

		/**
		 * Copies text to the clipboard and reports it.
		 *
		 * \param _swsText The text.
		 * \param _swsWhat What was copied.
		 **/
		void															Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat );

		/**
		 * Sets the message shown under the history.
		 *
		 * \param _swsText The message.
		 * \param _bError True for an error.
		 **/
		void															SetMessage( const CSecureWString &_swsText, bool _bError );

		/**
		 * Gets the color of a region.
		 *
		 * \param _ui8Region The region (CPeAddressMap::MX_REGION).
		 * \return Returns the color.
		 **/
		static COLORREF													RegionColor( uint8_t _ui8Region );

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
		 * Handles keys typed in the address box.
		 *
		 * \param _hWnd The address box.
		 * \param _uMsg The message.
		 * \param _wParam The first parameter.
		 * \param _lParam The second parameter.
		 * \param _uIdSubclass The subclass ID.
		 * \param _dwRefData The page.
		 * \return Returns the result of the message.
		 **/
		static LRESULT CALLBACK											InputProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData );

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
		 * WM_MOUSEMOVE.
		 **/
		virtual LSW_HANDLED												MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_MOUSELEAVE.
		 **/
		virtual LSW_HANDLED												MouseLeave() override;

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
