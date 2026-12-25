#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"

#include <functional>
#include <string>
#include <vector>

namespace mx {

	/**
	 * The Data Directories page: a map of where each directory lies in the image and the file, the 16-entry directory table
	 *	with a validation status for every entry, and an inspector with the entry's details, the result of each check, and its raw bytes.
	 **/
	class CPeDataDirectoriesPage : public CPeControl {
	public :
		CPeDataDirectoriesPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions offered for the selected entry. */
		enum MX_ACTIONS : uint32_t {
			MX_A_STRUCTURE,												/**< Show the entry on the PE Structure page. */
			MX_A_OPEN_IN_HEX,											/**< Open the directory's data (or the entry) in Deus Hex Machina. */
			MX_A_GO_TO_PAGE,											/**< Show the page that decodes the directory. */
		};

		/** The status of an entry. */
		enum MX_ENTRY_STATUS : uint32_t {
			MX_ES_PRESENT,												/**< The entry points to data and every check passed. */
			MX_ES_EMPTY,												/**< The address and size are zero. */
			MX_ES_NOT_DECLARED,											/**< The entry is beyond NumberOfRvaAndSizes. */
			MX_ES_WARNING,												/**< A check produced a warning. */
			MX_ES_INVALID,												/**< A check failed. */
		};

		/** The result of a check. */
		enum MX_RESULT : uint32_t {
			MX_R_PASS,													/**< The check passed. */
			MX_R_INFO,													/**< Information only. */
			MX_R_WARNING,												/**< Unusual, but the loader may accept it. */
			MX_R_ERROR,													/**< The entry is wrong. */
		};

		/** The Show filter. */
		enum MX_SHOW_FILTER : uint32_t {
			MX_SF_ALL,													/**< Every entry. */
			MX_SF_PRESENT,												/**< Entries that point to data. */
			MX_SF_EMPTY,												/**< Empty and undeclared entries. */
			MX_SF_ISSUES,												/**< Entries with warnings or errors. */
		};

		/** The ways addresses are shown. */
		enum MX_ADDRESS_MODE : uint32_t {
			MX_AM_RVA,													/**< Relative virtual addresses. */
			MX_AM_PREFERRED_VA,											/**< Virtual addresses at the preferred image base. */
			MX_AM_FILE_OFFSET,											/**< File offsets. */
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,												/**< Entry Details. */
			MX_IT_VALIDATION,											/**< Validation. */
			MX_IT_RAW,													/**< Raw Entry. */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_SHOW													= 500,
			MX_CI_FILTER,
			MX_CI_ADDRESSES,
			MX_CI_MAP,
			MX_CI_TABLE,
			MX_CI_STRUCTURE,
			MX_CI_OPEN_IN_HEX,
			MX_CI_GO_TO_PAGE,
			MX_CI_TABS,
			MX_CI_PROPERTIES,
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
		 * Gets the selected entry.
		 *
		 * \return Returns the index of the selected entry, or SIZE_MAX.
		 **/
		size_t															SelectedEntry() const { return m_sSelEntry; }

		/**
		 * Selects an entry, clearing the filters if they hide it.
		 *
		 * \param _sEntry The index of the entry.
		 **/
		void															SelectEntry( size_t _sEntry );

		/**
		 * Gets the bytes Open in Hex selects for an entry (the directory's file-backed data, or the 8-byte entry if it points to nothing in the file).
		 *
		 * \param _sEntry The index of the entry.
		 * \param _ui64Offset Receives the file offset.
		 * \param _ui64Size Receives the number of bytes.
		 * \return Returns true if there is something to select.
		 **/
		bool															HexTarget( size_t _sEntry, uint64_t &_ui64Offset, uint64_t &_ui64Size ) const;

		/**
		 * Gets the number of entries that point to data.
		 *
		 * \return Returns the number of present entries.
		 **/
		size_t															PresentCount() const;

		/**
		 * Gets the text for the status bar (the selected entry, its address, and its status).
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
		 * Determines whether another page decodes a directory.
		 *
		 * \param _ui32Dir The index of the directory.
		 * \return Returns true for the export, import, bound import, IAT, and delay-import directories.
		 **/
		static bool														HasPage( uint32_t _ui32Dir );

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui32Status The status (MX_ENTRY_STATUS).
		 * \return Returns the name.
		 **/
		static CSecureWString											StatusName( uint32_t _ui32Status );

		/**
		 * Gets the IMAGE_DIRECTORY_ENTRY_ constant of a directory.
		 *
		 * \param _ui32Dir The index of the directory.
		 * \param _bShort If true, the prefix is omitted.
		 * \return Returns the name.
		 **/
		static CSecureWString											ConstantName( uint32_t _ui32Dir, bool _bShort );

		/**
		 * Describes what a directory holds.
		 *
		 * \param _ui32Dir The index of the directory.
		 * \return Returns the description.
		 **/
		static CSecureWString											Purpose( uint32_t _ui32Dir );

		/**
		 * Sets the function called when an action button is clicked.
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS) and the index of the entry.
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
		/** The result of one check of an entry. */
		struct MX_CHECK {
			CSecureWString												swsCheck;									/**< What was checked. */
			uint32_t													ui32Result = MX_R_PASS;						/**< The result (MX_RESULT). */
			CSecureWString												swsDetail;									/**< The explanation. */
		};

		/** Information prepared for each entry. */
		struct MX_ENTRY_INFO {
			uint32_t													ui32Status = MX_ES_EMPTY;					/**< The status (MX_ENTRY_STATUS). */
			uint32_t													ui32VirtualAddress = 0;						/**< The address field (an RVA, or a file offset for the certificate table). */
			uint32_t													ui32Size = 0;								/**< The size field. */
			bool														bDeclared = false;							/**< True if the entry is within NumberOfRvaAndSizes. */
			bool														bPresent = false;							/**< True if the entry points to data. */
			CSecureWString												swsLocation;								/**< The section (or "Headers") that holds the start. */
			std::vector<MX_CHECK>										vChecks;									/**< The checks. */
			CSecureWString												swsSummary;									/**< The most important problem, or empty. */
		};

		/** The logical columns of the table. */
		enum MX_COLUMN_ID : size_t {
			MX_DC_INDEX,												/**< #. */
			MX_DC_NAME,													/**< Directory. */
			MX_DC_ADDRESS,												/**< Address. */
			MX_DC_SIZE,													/**< Size. */
			MX_DC_SECTION,												/**< Section. */
			MX_DC_OFFSET,												/**< File Offset. */
			MX_DC_STATUS,												/**< Status. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The Show drop-down. */
		CWidget *														m_pwShow = nullptr;
		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The Addresses drop-down. */
		CWidget *														m_pwAddresses = nullptr;
		/** The directory map. */
		CPeImageMap *													m_pimMap = nullptr;
		/** The directory table. */
		CPeTable *														m_ptTable = nullptr;
		/** The action buttons (Structure, Open in Hex, and Go to Page). */
		CWidget *														m_pwButtons[3] = {};
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The Entry Details and Raw Entry contents. */
		CPePropertyGrid *												m_ppgProperties = nullptr;
		/** The Validation contents. */
		CPeTable *														m_ptChecks = nullptr;
		/** The prepared information of each of the 16 entries. */
		std::vector<MX_ENTRY_INFO>										m_vInfo;
		/** The Show filter (MX_SHOW_FILTER). */
		uint32_t														m_ui32ShowFilter = MX_SF_ALL;
		/** The way addresses are shown (MX_ADDRESS_MODE). */
		uint32_t														m_ui32AddressMode = MX_AM_RVA;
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
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;
		/** The card around the toolbar, in content coordinates. */
		LSW_RECT														m_rToolbarCard = {};
		/** The card around the map, in content coordinates. */
		LSW_RECT														m_rMapCard = {};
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
		/** The positions of the toolbar labels ("Show" and "Addresses"), in content coordinates. */
		POINT															m_ptLabels[2] = {};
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
		 * Validates every entry and fills m_vInfo.
		 **/
		void															Analyze();

		/**
		 * Validates one entry.
		 *
		 * \param _ui32Dir The index of the entry.
		 * \param _eiInfo Receives the result.
		 **/
		void															AnalyzeEntry( uint32_t _ui32Dir, MX_ENTRY_INFO &_eiInfo ) const;

		/**
		 * Fills the directory map.
		 **/
		void															BuildMap();

		/**
		 * Rebuilds the table from the current filters.
		 **/
		void															Rebuild();

		/**
		 * Fills the inspector for the selected entry and updates the buttons.
		 **/
		void															UpdateInspector();

		/**
		 * Determines whether an entry passes the Show filter and the filter text.
		 *
		 * \param _sEntry The index of the entry.
		 * \return Returns true if the entry is shown.
		 **/
		bool															Shown( size_t _sEntry ) const;

		/**
		 * Gets the end of the part of a range that is backed by file data, starting at an RVA.
		 *
		 * \param _ui64Rva The start of the range.
		 * \param _ui64Size The size of the range.
		 * \return Returns the number of bytes from the start that are backed by file data (0 if the start is not).
		 **/
		uint64_t														BackedBytes( uint64_t _ui64Rva, uint64_t _ui64Size ) const;

		/**
		 * Gets the name of the section (or "Headers") that holds an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _ui32Section Receives the index of the section, or CPeObject::MX_ERROR.
		 * \return Returns the name, or an empty string if the RVA is outside every section and the headers.
		 **/
		CSecureWString													LocationName( uint64_t _ui64Rva, uint32_t &_ui32Section ) const;

		/**
		 * Formats the address of an entry in the selected address format.
		 *
		 * \param _sEntry The index of the entry.
		 * \return Returns the text, or a dash.
		 **/
		CSecureWString													AddressText( size_t _sEntry ) const;

		/**
		 * Formats the file offset of an entry's data.
		 *
		 * \param _sEntry The index of the entry.
		 * \return Returns the text, or a dash.
		 **/
		CSecureWString													FileOffsetText( size_t _sEntry ) const;

		/**
		 * Describes what an entry's data contains (counts read from the decoded directories).
		 *
		 * \param _sEntry The index of the entry.
		 * \return Returns the text, or an empty string.
		 **/
		CSecureWString													ContentsText( size_t _sEntry ) const;

		/**
		 * Gets the color of a directory (its swatch and its parts of the map).
		 *
		 * \param _ui32Dir The index of the directory.
		 * \return Returns the color.
		 **/
		static COLORREF													DirectoryColor( uint32_t _ui32Dir );

		/**
		 * Gets the color of a status.
		 *
		 * \param _ui32Status The status (MX_ENTRY_STATUS).
		 * \return Returns the color.
		 **/
		COLORREF														StatusColor( uint32_t _ui32Status ) const;

		/**
		 * Gets the icon of a status.
		 *
		 * \param _ui32Status The status (MX_ENTRY_STATUS).
		 * \return Returns the Segoe MDL2 Assets glyph.
		 **/
		static wchar_t													StatusIcon( uint32_t _ui32Status );

		/**
		 * Gets the name of a check result.
		 *
		 * \param _ui32Result The result (MX_RESULT).
		 * \return Returns the name.
		 **/
		static CSecureWString											ResultName( uint32_t _ui32Result );

		/**
		 * Gets the name of the page that decodes a directory.
		 *
		 * \param _ui32Dir The index of the directory.
		 * \return Returns the text of the Go to button.
		 **/
		static CSecureWString											PageButtonText( uint32_t _ui32Dir );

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
