#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeTls.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeTlsDiagram
	 * \brief Draws the initial per-thread TLS block (initialized data and zero fill), or byte regions in hexadecimal, DWORDs, or QWORDs.
	 **/
	class CPeTlsDiagram : public CPeControl {
	public :
		CPeTlsDiagram( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** What is drawn. */
		enum MX_MODE : uint32_t {
			MX_M_BLOCK,													/**< The layout of the TLS block. */
			MX_M_BYTES,													/**< Byte regions. */
		};

		/** Byte formats. */
		enum MX_FORMAT : uint32_t {
			MX_FM_HEX_ASCII,											/**< Bytes with ASCII. */
			MX_FM_DWORDS,												/**< Little-endian DWORDs. */
			MX_FM_QWORDS,												/**< Little-endian QWORDs. */
		};

		/** The kinds of bytes. */
		enum MX_BYTE_KIND : uint8_t {
			MX_BK_DATA,													/**< Bytes from the file. */
			MX_BK_FIELD,												/**< A highlighted field. */
			MX_BK_POINTER,												/**< A pointer. */
			MX_BK_TERMINATOR,											/**< A null terminator. */
			MX_BK_SYNTHESIZED,											/**< Zero bytes the loader supplies (no file offset). */
		};


		// == Types.
		/** A region of bytes. */
		struct MX_REGION {
			CSecureWString												swsTitle;									/**< The title. */
			CSecureWString												swsNote;									/**< Text after the title. */
			uint64_t													ui64Base = 0;								/**< The address shown for the first byte. */
			bool														bRelative = false;							/**< True to label rows as offsets (+0x0000). */
			std::vector<uint8_t>										vBytes;										/**< The bytes. */
			std::vector<uint8_t>										vKinds;										/**< The kind of each byte (MX_BYTE_KIND); missing entries are MX_BK_DATA. */
			uint64_t													ui64Hidden = 0;								/**< Bytes not shown because of the display limit. */
		};

		/** The data to draw. */
		struct MX_DATA {
			bool														bValid = false;								/**< True if there is something to draw. */
			CSecureWString												swsMessage;									/**< Shown instead of the content. */
			uint64_t													ui64Initialized = 0;						/**< The initialized size (MX_M_BLOCK). */
			uint64_t													ui64ZeroFill = 0;							/**< The zero fill (MX_M_BLOCK). */
			uint64_t													ui64FileBacked = 0;							/**< The file-backed part of the initialized data (MX_M_BLOCK). */
			CSecureWString												swsAlignment;								/**< The requested alignment (MX_M_BLOCK). */
			uint32_t													ui32Format = MX_FM_HEX_ASCII;				/**< The format (MX_M_BYTES). */
			std::vector<MX_REGION>										vRegions;									/**< The regions (MX_M_BYTES). */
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
		uint32_t														m_ui32Mode = MX_M_BLOCK;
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
	 * Class CPeTlsPage
	 * \brief The Thread Local Storage page: the fields of IMAGE_TLS_DIRECTORY, the callback array, the template, the index storage, relocations, and validation.
	 **/
	class CPeTlsPage : public CPeControl {
	public :
		CPeTlsPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Select an item on the PE Structure page (the value is its lParam). */
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_DISASSEMBLE,											/**< Show code in the disassembler (file offset, size). */
			MX_A_GO_TO_SECTION,											/**< Show a section on the Sections page (the value is the section index). */
			MX_A_GO_TO_RELOCATION,										/**< Show the relocation that patches an RVA (the value is the RVA). */
		};

		/** Address modes. */
		enum MX_ADDRESS_MODES : uint32_t {
			MX_AM_PREFERRED_VA,
			MX_AM_RVA,
			MX_AM_FILE_OFFSET,
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_CALLBACKS,
			MX_IT_TEMPLATE,
			MX_IT_INDEX,
			MX_IT_RELOCATIONS,
			MX_IT_DETAILS,
			MX_IT_RAW,
			MX_IT_VALIDATION,
		};

		/** Template scopes. */
		enum MX_TEMPLATE_SCOPE : uint32_t {
			MX_TS_BLOCK,
			MX_TS_INITIALIZED,
		};

		/** Raw-byte scopes. */
		enum MX_RAW_SCOPE : uint32_t {
			MX_RS_DIRECTORY,
			MX_RS_FIELD,
			MX_RS_CALLBACKS,
			MX_RS_TEMPLATE,
			MX_RS_INDEX,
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
			MX_CI_ADDRESSES,
			MX_CI_TEMPLATE_IN_HEX,
			MX_CI_INDEX_IN_HEX,
			MX_CI_LIST,
			MX_CI_FIELD_IN_HEX,
			MX_CI_FOLLOW_ADDRESS,
			MX_CI_TABS,
			MX_CI_SHOW_TERMINATOR,
			MX_CI_ARRAY_IN_HEX,
			MX_CI_CALLBACKS,
			MX_CI_SLOT_IN_HEX,
			MX_CI_CALLBACK_IN_HEX,
			MX_CI_DISASSEMBLE,
			MX_CI_BLOCK,
			MX_CI_TEMPLATE_SCOPE,
			MX_CI_FORMAT,
			MX_CI_OPEN_TEMPLATE,
			MX_CI_EXTRACT_TEMPLATE,
			MX_CI_EXPORT_BLOCK,
			MX_CI_BYTES,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_RELOCATIONS,
			MX_CI_STORAGE_IN_HEX,
			MX_CI_GO_TO_RELOCATION,
			MX_CI_REFERENCES,
			MX_CI_RAW_SCOPE,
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
		 * Gets the TLS directory (for other parts of MHS X).
		 *
		 * \return Returns the parsed directory.
		 **/
		const CPeTls &													Tls() const { return m_tTls; }

		/**
		 * Called when symbols are loaded or released for any image.
		 *
		 * \param _wsImagePath The image.
		 **/
		void															SymbolsChanged( const std::wstring &_wsImagePath );

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selected field.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary, the fields, and the callbacks.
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
		/** The TLS directory. */
		CPeTls															m_tTls;
		/** The selected field (CPeTls::MX_FIELD_ID). */
		size_t															m_sSelField = CPeTls::MX_F_CALLBACKS;
		/** The selected callback-array element. */
		size_t															m_sSelCallback = SIZE_MAX;
		/** The selected relocation row. */
		size_t															m_sSelReloc = SIZE_MAX;
		/** The selected reference. */
		size_t															m_sSelReference = SIZE_MAX;
		/** The address mode (MX_ADDRESS_MODES). */
		uint32_t														m_ui32AddressMode = MX_AM_PREFERRED_VA;
		/** The template scope (MX_TEMPLATE_SCOPE). */
		uint32_t														m_ui32TemplateScope = MX_TS_BLOCK;
		/** The byte format (CPeTlsDiagram::MX_FORMAT). */
		uint32_t														m_ui32Format = CPeTlsDiagram::MX_FM_HEX_ASCII;
		/** The raw-byte scope (MX_RAW_SCOPE). */
		uint32_t														m_ui32RawScope = MX_RS_DIRECTORY;
		/** True to show the null terminator in the callback list. */
		bool															m_bShowTerminator = true;
		/** The references found by Find References. */
		std::vector<CPeTls::MX_REFERENCE>								m_vReferences;
		/** The RVA the references point to. */
		uint32_t														m_ui32ReferenceRva = 0;
		/** True if Find References has run for m_ui32ReferenceRva. */
		bool															m_bReferencesValid = false;
		/** The result of the last export or extraction. */
		CSecureWString													m_swsMessage;
		/** True if the last export or extraction failed. */
		bool															m_bMessageError = false;
		/** The summary segments (label, value). */
		std::vector<std::pair<CSecureWString, CSecureWString>>			m_vSummary;
		/** The allocation segments (label, value). */
		std::vector<std::pair<CSecureWString, CSecureWString>>			m_vAllocation;

		/** The Directory in Hex button. */
		CWidget *														m_pwDirectoryInHex = nullptr;
		/** The address drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** Template in Hex and Index in Hex. */
		CWidget *														m_pwToolButtons[2] = {};
		/** The field list. */
		CPeTable *														m_ptList = nullptr;
		/** Field in Hex and Follow Address. */
		CWidget *														m_pwButtons[2] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The Show null terminator check box. */
		CWidget *														m_pwShowTerminator = nullptr;
		/** The Callback Array in Hex button. */
		CWidget *														m_pwArrayInHex = nullptr;
		/** The callback list. */
		CPeTable *														m_ptCallbacks = nullptr;
		/** Slot in Hex, Callback in Hex, and Disassemble Callback. */
		CWidget *														m_pwCallbackButtons[3] = {};
		/** The block diagram. */
		CPeTlsDiagram *													m_ptdBlock = nullptr;
		/** The template-scope drop-down. */
		CWidget *														m_pwTemplateScope = nullptr;
		/** The format drop-down. */
		CWidget *														m_pwFormat = nullptr;
		/** Open Template in Hex, Extract Template, and Export Initial Block. */
		CWidget *														m_pwTemplateButtons[3] = {};
		/** The byte diagram (Template & Layout and Raw Bytes). */
		CPeTlsDiagram *													m_ptdBytes = nullptr;
		/** The left property grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The right property grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** The relocation list. */
		CPeTable *														m_ptRelocations = nullptr;
		/** Storage in Hex and Go to Relocation. */
		CWidget *														m_pwRelocButtons[2] = {};
		/** The reference list. */
		CPeTable *														m_ptReferences = nullptr;
		/** The raw-byte scope drop-down. */
		CWidget *														m_pwRawScope = nullptr;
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
		/** The block card on the Template & Layout tab. */
		LSW_RECT														m_rBlockCard = {};
		/** The position of the Addresses label. */
		POINT															m_ptAddressLabel = {};
		/** The top of the list footer. */
		int																m_iListFootY = 0;
		/** The top of the inspector header. */
		int																m_iInspectorHeadY = 0;
		/** The top of the content area of the inspector. */
		int																m_iContentTop = 0;
		/** The top of the header line of the Callbacks tab. */
		int																m_iTabHeadY = 0;
		/** The top of the note under a table. */
		int																m_iNoteY = 0;
		/** The number of note lines. */
		int																m_iNoteLines = 0;
		/** Positions of the labels of the tab drop-downs. */
		POINT															m_ptTabLabels[2] = {};
		/** The top of the title above the reference list. */
		int																m_iReferenceTitleY = 0;
		/** The height of a toolbar control. */
		int																m_iCtrlH = 0;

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
		 * Builds the summary and allocation lines.
		 **/
		void															BuildSummary();

		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Fills the field list.
		 **/
		void															FillList();

		/**
		 * Fills the callback list.
		 **/
		void															FillCallbacks();

		/**
		 * Fills the relocation list.
		 **/
		void															FillRelocations();

		/**
		 * Fills the reference list.
		 **/
		void															FillReferences();

		/**
		 * Fills the inspector for the selected tab.
		 **/
		void															UpdateInspector();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Performs Follow Address for the selected field.
		 **/
		void															FollowAddress();

		/**
		 * Finds references to an RVA and shows them on the Field Details tab.
		 *
		 * \param _ui32Rva The RVA.
		 **/
		void															FindReferences( uint32_t _ui32Rva );

		/**
		 * Selects bytes of the image in Deus Hex Machina.
		 *
		 * \param _ui32Rva The RVA.
		 * \param _ui64Size The number of bytes.
		 * \param _bDisassemble True to disassemble instead.
		 * \return Returns true if the bytes have a file offset.
		 **/
		bool															ShowRva( uint32_t _ui32Rva, uint64_t _ui64Size, bool _bDisassemble );

		/**
		 * Shows the context menu of the field list.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															ListMenu( INT _iX, INT _iY );

		/**
		 * Shows the context menu of the callback list.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															CallbackMenu( INT _iX, INT _iY );

		/**
		 * Saves the template or the initial TLS block.
		 *
		 * \param _bBlock True to append the zero fill.
		 **/
		void															SaveTemplate( bool _bBlock );

		/**
		 * Exports the callback list to a file.
		 **/
		void															ExportCallbacks();

		/**
		 * Writes bytes to a file chosen by the user.
		 *
		 * \param _wsDefault The suggested file name.
		 * \param _pui8Data The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if the file was written.
		 **/
		bool															SaveBytes( const std::wstring &_wsDefault, const uint8_t * _pui8Data, size_t _sSize );

		/**
		 * Gets the cells of a field row.
		 *
		 * \param _sField The field (CPeTls::MX_FIELD_ID).
		 * \return Returns the cells in column order.
		 **/
		std::vector<CSecureWString>										FieldCells( size_t _sField ) const;

		/**
		 * Gets the cells of a callback row.
		 *
		 * \param _sCallback The callback-array element.
		 * \return Returns the cells in column order.
		 **/
		std::vector<CSecureWString>										CallbackCells( size_t _sCallback ) const;

		/**
		 * Formats a stored VA for the current address mode.
		 *
		 * \param _ui64Va The VA.
		 * \param _tTarget Its target.
		 * \return Returns the address.
		 **/
		CSecureWString													StoredAddressText( uint64_t _ui64Va, const CPeTls::MX_TARGET &_tTarget ) const;

		/**
		 * Formats an RVA for the current address mode.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the address, or a dash if it has no file offset in File Offset mode.
		 **/
		CSecureWString													AddressText( uint32_t _ui32Rva ) const;

		/**
		 * Formats a VA with the pointer width.
		 *
		 * \param _ui64Va The VA.
		 * \return Returns the text.
		 **/
		CSecureWString													VaText( uint64_t _ui64Va ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section.
		 * \return Returns the name, or a dash.
		 **/
		CSecureWString													SectionText( size_t _sSection ) const;

		/**
		 * Gets the file offset of a field.
		 *
		 * \param _sField The field (CPeTls::MX_FIELD_ID).
		 * \param _ui64Offset Receives the file offset.
		 * \return Returns true if the field has a file offset.
		 **/
		bool															FieldFileOffset( size_t _sField, uint64_t &_ui64Offset ) const;

		/**
		 * Determines whether a field can be followed.
		 *
		 * \param _sField The field (CPeTls::MX_FIELD_ID).
		 * \return Returns true for a nonzero VA inside the image, except EndAddressOfRawData.
		 **/
		bool															CanFollow( size_t _sField ) const;

		/**
		 * Gets the display name of a symbol.
		 *
		 * \param _sName The raw name.
		 * \return Returns the demangled name, or the raw name.
		 **/
		static CSecureWString											DisplayName( const std::string &_sName );

		/**
		 * Gets the text of a size in bytes.
		 *
		 * \param _ui64Bytes The size.
		 * \return Returns the size with its unit.
		 **/
		static CSecureWString											BytesText( uint64_t _ui64Bytes );

		/**
		 * Gets the width of the content.
		 *
		 * \return Returns the width in pixels.
		 **/
		int																ContentWidth() const;

		/**
		 * Measures and optionally draws the summary lines under the title.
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
