#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeExceptions.h"
#include "MXPeObject.h"
#include "../Symbols/MXSymbolManager.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeExceptionDiagram
	 * \brief Draws the stack layout after a prolog, or the bytes of a runtime-function record and its unwind information.
	 **/
	class CPeExceptionDiagram : public CPeControl {
	public :
		CPeExceptionDiagram( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** What is drawn. */
		enum MX_MODE : uint32_t {
			MX_M_STACK,													/**< The stack layout. */
			MX_M_RAW,													/**< The raw bytes. */
		};


		// == Types.
		/** A block of bytes with labeled segments. */
		struct MX_BLOCK {
			CSecureWString												swsTitle;									/**< The title (such as RUNTIME_FUNCTION). */
			CSecureWString												swsNote;									/**< Text after the title (such as the RVA). */
			std::vector<uint8_t>										vBytes;										/**< The bytes. */
			std::vector<CPeExceptions::MX_SEGMENT>						vSegments;									/**< The segments. */
		};

		/** The data to draw. */
		struct MX_DATA {
			bool														bValid = false;								/**< True if there is something to draw. */
			CSecureWString												swsMessage;									/**< Shown instead of the content. */
			std::vector<CPeExceptions::MX_STACK_ITEM>					vStack;										/**< The stack items. */
			uint32_t													ui32StackSize = 0;							/**< The stack adjustment. */
			bool														bFramePointer = false;						/**< True if a frame pointer is established. */
			uint32_t													ui32FramePointer = 0;						/**< The frame pointer as an offset from the stack pointer. */
			CSecureWString												swsFrameRegister;							/**< The frame register. */
			std::vector<MX_BLOCK>										vBlocks;									/**< The raw blocks. */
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


	protected :
		// == Members.
		/** The mode. */
		uint32_t														m_ui32Mode = MX_M_STACK;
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

		/**
		 * Gets the fill and border colors of a stack item.
		 *
		 * \param _ui32Kind The kind (CPeExceptions::MX_STACK_KIND).
		 * \param _crFill Receives the fill color.
		 * \param _crBorder Receives the border color.
		 **/
		static void														StackColors( uint32_t _ui32Kind, COLORREF &_crFill, COLORREF &_crBorder );

		/**
		 * Gets the color of a segment.
		 *
		 * \param _ui32Kind The kind (CPeExceptions::MX_SEGMENT_KIND).
		 * \return Returns the color.
		 **/
		static COLORREF													SegmentColor( uint32_t _ui32Kind );
	};

	/**
	 * Class CPeExceptionsPage
	 * \brief The Exception Table page: runtime-function entries, unwind information, handlers, and chains.
	 **/
	class CPeExceptionsPage : public CPeControl {
	public :
		CPeExceptionsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Select an item on the PE Structure page (the value is its lParam). */
			MX_A_RECORD_IN_HEX,											/**< Select a runtime-function record in Deus Hex Machina. */
			MX_A_UNWIND_IN_HEX,											/**< Select unwind information in Deus Hex Machina. */
			MX_A_CODE_IN_HEX,											/**< Select code bytes in Deus Hex Machina. */
			MX_A_DISASSEMBLE,											/**< Show code in the disassembler. */
			MX_A_GO_TO_SECTION,											/**< Show a section on the Sections page (the value is the section index). */
		};

		/** Kind filters. */
		enum MX_KIND_FILTER : uint32_t {
			MX_KF_ALL,
			MX_KF_NO_HANDLER,
			MX_KF_EHANDLER,
			MX_KF_UHANDLER,
			MX_KF_CHAINED,
		};

		/** Address modes. */
		enum MX_ADDRESS_MODES : uint32_t {
			MX_AM_RVA,
			MX_AM_PREFERRED_VA,
			MX_AM_FILE_OFFSET,
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,
			MX_IT_CODES,
			MX_IT_HANDLER,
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
			MX_CI_FILTER												= 800,
			MX_CI_KIND,
			MX_CI_ADDRESSES,
			MX_CI_FIND_EDIT,
			MX_CI_FIND,
			MX_CI_LIST,
			MX_CI_RECORD_IN_HEX,
			MX_CI_UNWIND_IN_HEX,
			MX_CI_DISASSEMBLE,
			MX_CI_DISASSEMBLE_HANDLER,
			MX_CI_GO_TO_PRIMARY,
			MX_CI_TABS,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_CODES,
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
		 * Gets the number of entries.
		 *
		 * \return Returns the number of runtime-function entries.
		 **/
		size_t															EntryCount() const { return m_eExceptions.Entries().size(); }

		/**
		 * Gets the exception data (for other parts of MHS X).
		 *
		 * \return Returns the parsed exception directory.
		 **/
		const CPeExceptions &											Exceptions() const { return m_eExceptions; }

		/**
		 * Called when symbols are loaded or released for any image.
		 *
		 * \param _wsImagePath The image.
		 **/
		void															SymbolsChanged( const std::wstring &_wsImagePath );

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selected entry.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary and the shown entries.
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


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The exception directory. */
		CPeExceptions													m_eExceptions;
		/** Display names (demangled) of the entries. */
		std::vector<CSecureWString>										m_vNames;
		/** Lowercase search text of the unwind records. */
		std::vector<std::wstring>										m_vUnwindHay;
		/** The selected entry. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** The entries shown. */
		std::vector<size_t>												m_vShown;
		/** The distinct unwind records among the shown entries. */
		size_t															m_sShownUnwinds = 0;
		/** The lowercase filter. */
		CSecureWString													m_swsFilter;
		/** The kind filter (MX_KIND_FILTER). */
		uint32_t														m_ui32Kind = MX_KF_ALL;
		/** The address mode (MX_ADDRESS_MODES). */
		uint32_t														m_ui32AddressMode = MX_AM_RVA;
		/** The address mode the columns were built for. */
		uint32_t														m_ui32ColumnsMode = 0xFFFFFFFF;
		/** The result of the last Find. */
		CSecureWString													m_swsFindResult;
		/** True if the last Find failed. */
		bool															m_bFindError = false;
		/** The subtitle segments (label, value). */
		std::vector<std::pair<CSecureWString, CSecureWString>>			m_vSummary;

		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The kind drop-down. */
		CWidget *														m_pwKind = nullptr;
		/** The address drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The Find Address edit control. */
		CWidget *														m_pwFindEdit = nullptr;
		/** The Find button. */
		CWidget *														m_pwFind = nullptr;
		/** The runtime-function list. */
		CPeTable *														m_ptList = nullptr;
		/** The inspector buttons. */
		CWidget *														m_pwButtons[5] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The left property grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The right property grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** The unwind-code table. */
		CPeTable *														m_ptCodes = nullptr;
		/** The diagram. */
		CPeExceptionDiagram *											m_pedDiagram = nullptr;
		/** The validation table. */
		CPeTable *														m_ptChecks = nullptr;

		/** The message card (no directory or no decoder). */
		LSW_RECT														m_rMessageCard = {};
		/** The toolbar card. */
		LSW_RECT														m_rToolbarCard = {};
		/** The list card. */
		LSW_RECT														m_rListCard = {};
		/** The inspector card. */
		LSW_RECT														m_rInspectorCard = {};
		/** Label positions (Kind, Addresses, Find address). */
		POINT															m_ptLabels[3] = {};
		/** The left edge of the Find result. */
		int																m_iFindResultX = 0;
		/** The top of the list footer. */
		int																m_iListFootY = 0;
		/** The top of the inspector header. */
		int																m_iInspectorHeadY = 0;
		/** The top of the content area of the inspector. */
		int																m_iContentTop = 0;
		/** The top of the note under the unwind-code table. */
		int																m_iCodesNoteY = 0;
		/** The left edge and top of the stack-layout title. */
		POINT															m_ptStackTitle = {};
		/** The top of the stack-layout note. */
		int																m_iStackNoteY = 0;
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;
		/** The note under the unwind-code table. */
		CSecureWString													m_swsCodesNote;
		/** The note under the stack layout. */
		CSecureWString													m_swsStackNote;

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
		 * Builds the display names of the entries from exports and, when they are loaded, debugging symbols.
		 **/
		void															BuildNames();

		/**
		 * Applies the filters and fills the list.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the list from m_vShown.
		 **/
		void															FillList();

		/**
		 * Fills the inspector for the selected entry.
		 **/
		void															UpdateInspector();

		/**
		 * Enables the inspector buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Selects an entry, clearing the filters if they hide it.
		 *
		 * \param _sEntry The entry.
		 **/
		void															SelectEntry( size_t _sEntry );

		/**
		 * Performs Find Address.
		 **/
		void															FindAddress();

		/**
		 * Shows the context menu of the list.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															ListMenu( INT _iX, INT _iY );

		/**
		 * Exports entries to a file.
		 *
		 * \param _vEntries The entries.
		 **/
		void															ExportEntries( const std::vector<size_t> &_vEntries );

		/**
		 * Determines whether an entry passes the filters.
		 *
		 * \param _sEntry The entry.
		 * \return Returns true if the entry matches.
		 **/
		bool															Matches( size_t _sEntry ) const;

		/**
		 * Formats an address for the current address mode.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the address, or a dash if it has no file offset in File Offset mode.
		 **/
		CSecureWString													AddressText( uint32_t _ui32Rva ) const;

		/**
		 * Formats an RVA with its file offset, if any.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the file offset or a description.
		 **/
		CSecureWString													FileOffsetText( uint64_t _ui32Rva ) const;

		/**
		 * Gets the cells of an entry.
		 *
		 * \param _sEntry The entry.
		 * \return Returns the cells in column order.
		 **/
		std::vector<CSecureWString>										EntryCells( size_t _sEntry ) const;

		/**
		 * Gets the display name of a symbol.
		 *
		 * \param _sName The raw name.
		 * \return Returns the demangled name, or the raw name.
		 **/
		static CSecureWString											DisplayName( const std::string &_sName );

		/**
		 * Gets the index text of an entry.
		 *
		 * \param _sEntry The entry.
		 * \return Returns the index (1-based, at least two digits).
		 **/
		CSecureWString													IndexText( size_t _sEntry ) const;

		/**
		 * Gets the color of a status.
		 *
		 * \param _ui32Status The status (CPeExceptions::MX_STATUS).
		 * \return Returns the color.
		 **/
		COLORREF														StatusColor( uint32_t _ui32Status ) const;

		/**
		 * Gets the text of a status with its symbol.
		 *
		 * \param _ui32Status The status (CPeExceptions::MX_STATUS).
		 * \return Returns the text.
		 **/
		static CSecureWString											StatusLabel( uint32_t _ui32Status );

		/**
		 * Parses a hexadecimal number.
		 *
		 * \param _wsText The text.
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
