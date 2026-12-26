#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeRichHeader.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeRichBarChart
	 * \brief Draws labeled horizontal bars (for example object counts by language or by toolset), highlighting the hovered bar.
	 **/
	class CPeRichBarChart : public CPeControl {
	public :
		CPeRichBarChart( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A bar. */
		struct MX_BAR {
			CSecureWString												swsLabel;									/**< The label at the left. */
			uint64_t													ui64Value = 0;								/**< The value. */
			COLORREF													crColor = 0;								/**< The color of the bar. */
			CSecureWString												swsNote;									/**< Text drawn after the value. */
		};


		// == Functions.
		/**
		 * Sets the bars.
		 *
		 * \param _swsTitle The title.
		 * \param _vBars The bars.
		 * \param _swsEmpty The text shown when there are no bars.
		 **/
		void															SetBars( const CSecureWString &_swsTitle, const std::vector<MX_BAR> &_vBars, const CSecureWString &_swsEmpty );

		/**
		 * Gets the height needed to show every bar.
		 *
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight() const;


	protected :
		// == Members.
		/** The title. */
		CSecureWString													m_swsTitle;
		/** The bars. */
		std::vector<MX_BAR>												m_vBars;
		/** The text shown when there are no bars. */
		CSecureWString													m_swsEmpty;
		/** The hovered bar, or SIZE_MAX. */
		size_t															m_sHover = SIZE_MAX;


		// == Functions.
		/**
		 * Gets the height of one bar row.
		 *
		 * \return Returns the height in pixels.
		 **/
		int																RowHeight() const;

		/**
		 * Gets the top of the first bar row.
		 *
		 * \return Returns the offset from the top of the control.
		 **/
		int																BarsTop() const;

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * WM_MOUSEMOVE.
		 **/
		virtual LSW_HANDLED												MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_MOUSELEAVE.
		 **/
		virtual LSW_HANDLED												MouseLeave() override;
	};

	/**
	 * Class CPeRichHeaderPage
	 * \brief The Rich Header page: decodes the undocumented record of build tools that Microsoft's linker writes between the DOS stub and the
	 *	PE header, identifies the compilers, assemblers, and linker that built the file, validates the checksum, and shows the raw layout and
	 *	fingerprints used to cluster related binaries.
	 **/
	class CPeRichHeaderPage : public CPeControl {
	public :
		CPeRichHeaderPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
		};

		/** The tabs. */
		enum MX_TAB : size_t {
			MX_T_RECORD,
			MX_T_TOOLCHAIN,
			MX_T_INTEGRITY,
			MX_T_LAYOUT,
			MX_T_FINGERPRINTS,
		};

		/** Grouping of the record table. */
		enum MX_GROUPING : uint32_t {
			MX_G_NONE,
			MX_G_TOOLSET,
			MX_G_CATEGORY,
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
			MX_CI_HEADER_IN_HEX											= 900,
			MX_CI_EXPORT,
			MX_CI_FILTER,
			MX_CI_CATEGORY,
			MX_CI_GROUP,
			MX_CI_RECORDS,
			MX_CI_RECORD_IN_HEX,
			MX_CI_COPY_COMPID,
			MX_CI_TABS,
			MX_CI_RECORD_GRID,
			MX_CI_RECORD_ENCODING,
			MX_CI_CATEGORY_CHART,
			MX_CI_TOOLSET_CHART,
			MX_CI_TOOLCHAIN_GRID,
			MX_CI_INTEGRITY_GRID,
			MX_CI_FINDINGS,
			MX_CI_MAP,
			MX_CI_DWORDS,
			MX_CI_FINGERPRINT_GRID,
			MX_CI_COPY_HASH,
			MX_CI_COPY_SHA256,
			MX_CI_COPY_SIGNATURE,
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
		 * Gets the decoded Rich header.
		 *
		 * \return Returns the Rich header.
		 **/
		const CPeRichHeader &											RichHeader() const { return m_rhRich; }

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the header and the selected record.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary, the records, and the findings.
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

		/** A group of the record table. */
		struct MX_TABLE_GROUP {
			CSecureWString												swsName;									/**< The name. */
			uint64_t													ui64Rank = 0;								/**< The sort rank. */
			std::vector<size_t>											vRecords;									/**< The records. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The decoded header. */
		CPeRichHeader													m_rhRich;
		/** The MD5 of the decoded header (the Rich header hash). */
		CSecureWString													m_swsMd5;
		/** The SHA-256 of the decoded header. */
		CSecureWString													m_swsSha256;
		/** The MD5 of the header as stored. */
		CSecureWString													m_swsRawMd5;
		/** The comp.id signature. */
		CSecureWString													m_swsSignature;
		/** The visible records. */
		std::vector<size_t>												m_vShown;
		/** The groups of the record table. */
		std::vector<MX_TABLE_GROUP>										m_vGroups;
		/** The collapsed groups (by name). */
		std::set<std::wstring>											m_sCollapsed;
		/** The filter text (lower case). */
		std::wstring													m_wsFilter;
		/** The category filter (MX_CATEGORY, or MX_C_TOTAL for all). */
		uint32_t														m_ui32Category = CPeRichHeader::MX_C_TOTAL;
		/** The grouping (MX_GROUPING). */
		uint32_t														m_ui32Grouping = MX_G_NONE;
		/** The selected record, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The message under the record table. */
		CSecureWString													m_swsMessage;
		/** True if m_swsMessage is an error. */
		bool															m_bMessageError = false;
		/** The labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** True while controls are being filled. */
		bool															m_bUpdating = false;

		/** Header in Hex. */
		CWidget *														m_pwHeaderInHex = nullptr;
		/** Export. */
		CWidget *														m_pwExport = nullptr;
		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The category drop-down. */
		CWidget *														m_pwCategory = nullptr;
		/** The grouping drop-down. */
		CWidget *														m_pwGroup = nullptr;
		/** The records. */
		CPeTable *														m_ptRecords = nullptr;
		/** Record in Hex and Copy Comp.ID. */
		CWidget *														m_pwRecordButtons[2] = {};
		/** The tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The identity of the selected record. */
		CPePropertyGrid *												m_ppgRecord = nullptr;
		/** The encoding of the selected record. */
		CPePropertyGrid *												m_ppgEncoding = nullptr;
		/** Objects by language. */
		CPeRichBarChart *												m_prbcCategories = nullptr;
		/** Objects by toolset. */
		CPeRichBarChart *												m_prbcToolsets = nullptr;
		/** The toolchain summary. */
		CPePropertyGrid *												m_ppgToolchain = nullptr;
		/** The checksum. */
		CPePropertyGrid *												m_ppgIntegrity = nullptr;
		/** The findings. */
		CPeTable *														m_ptFindings = nullptr;
		/** The byte map. */
		CPeImageMap *													m_pimMap = nullptr;
		/** The decoded dwords. */
		CPeTable *														m_ptDwords = nullptr;
		/** The fingerprints. */
		CPePropertyGrid *												m_ppgFingerprints = nullptr;
		/** Copy Rich Hash, Copy SHA-256, and Copy Comp.ID Signature. */
		CWidget *														m_pwCopyButtons[3] = {};

		/** The summary card. */
		LSW_RECT														m_rMessageCard = {};
		/** The toolbar card. */
		LSW_RECT														m_rToolCard = {};
		/** The record card. */
		LSW_RECT														m_rListCard = {};
		/** The tab card. */
		LSW_RECT														m_rTabCard = {};
		/** The height of a native control. */
		int																m_iCtrlH = 0;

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
		 * Calculates the fingerprints.
		 **/
		void															CalculateFingerprints();

		/**
		 * Applies the filter, the category, and the grouping, and fills the record table.
		 **/
		void															FillRecords();

		/**
		 * Fills the tabs that do not depend on the selection.
		 **/
		void															FillStatic();

		/**
		 * Fills the Record tab.
		 **/
		void															UpdateRecord();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Selects a record.
		 *
		 * \param _sRecord The record, or SIZE_MAX.
		 **/
		void															SelectRecord( size_t _sRecord );

		/**
		 * Determines whether a record passes the filter and the category.
		 *
		 * \param _sRecord The record.
		 * \return Returns true if the record is shown.
		 **/
		bool															Matches( size_t _sRecord ) const;

		/**
		 * Gets the cells of a record.
		 *
		 * \param _sRecord The record.
		 * \return Returns #, Comp.ID, Product ID, Build, Product, Tool, Toolset, Count, and Share.
		 **/
		std::vector<CSecureWString>										RecordCells( size_t _sRecord ) const;

		/**
		 * Gets the toolset of a record, with a tilde when the build is not an exact match.
		 *
		 * \param _sRecord The record.
		 * \return Returns the toolset, or a dash.
		 **/
		CSecureWString													ToolsetText( size_t _sRecord ) const;

		/**
		 * Gets the newest Visual Studio release named by the records.
		 *
		 * \return Returns the release, or an empty string.
		 **/
		CSecureWString													NewestToolset() const;

		/**
		 * Shows the record table's context menu.
		 *
		 * \param _iX The screen X (-1 for the keyboard).
		 * \param _iY The screen Y (-1 for the keyboard).
		 * \return Returns true if the menu was handled.
		 **/
		bool															RecordMenu( INT _iX, INT _iY );

		/**
		 * Builds an export.
		 *
		 * \param _ui32Format The format (MX_EXPORT_FORMAT).
		 * \param _vRecords The records to include.
		 * \return Returns the text.
		 **/
		CSecureWString													ExportText( uint32_t _ui32Format, const std::vector<size_t> &_vRecords ) const;

		/**
		 * Asks for a file and exports records.
		 *
		 * \param _vRecords The records to include.
		 **/
		void															Export( const std::vector<size_t> &_vRecords );

		/**
		 * Selects a range in Deus Hex Machina.
		 *
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The size.
		 **/
		void															RangeInHex( uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Copies text to the clipboard and reports it.
		 *
		 * \param _swsText The text.
		 * \param _swsWhat What was copied.
		 **/
		void															Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat );

		/**
		 * Sets the message shown under the record table.
		 *
		 * \param _swsText The message.
		 * \param _bError True for an error.
		 **/
		void															SetMessage( const CSecureWString &_swsText, bool _bError );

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
		 * Gets the color of a category.
		 *
		 * \param _ui8Category The category (CPeRichHeader::MX_CATEGORY).
		 * \return Returns the color.
		 **/
		static COLORREF													CategoryColor( uint8_t _ui8Category );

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
