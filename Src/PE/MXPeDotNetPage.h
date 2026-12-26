#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeDotNet.h"
#include "MXPeObject.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeDotNetPage
	 * \brief The .NET Inspector page: the CLI header and metadata, a browsable tree of namespaces, types, and members with decoded
	 *	signatures and IL disassembly, every metadata table, the metadata heaps, assembly and native references, manifest resources, and
	 *	custom attributes.
	 **/
	class CPeDotNetPage : public CPeControl {
	public :
		CPeDotNetPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
		};

		/** The tabs. */
		enum MX_TAB : size_t {
			MX_T_OVERVIEW,
			MX_T_TYPES,
			MX_T_TABLES,
			MX_T_HEAPS,
			MX_T_REFERENCES,
			MX_T_RESOURCES,
			MX_T_ATTRIBUTES,
		};

		/** Kinds of tree nodes (the top 4 bits of a tree row ID). */
		enum MX_NODE : uint32_t {
			MX_N_NAMESPACE												= 1,
			MX_N_TYPE													= 2,
			MX_N_FIELD													= 3,
			MX_N_METHOD													= 4,
			MX_N_PROPERTY												= 5,
			MX_N_EVENT													= 6,
		};

		/** Heaps shown on the Heaps tab. */
		enum MX_HEAP : uint32_t {
			MX_H_STRINGS,
			MX_H_US,
			MX_H_BLOB,
			MX_H_GUID,
		};

		/** Export formats. */
		enum MX_EXPORT : uint32_t {
			MX_E_REPORT,
			MX_E_TYPES,
			MX_E_IL,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_HEADER_IN_HEX											= 900,
			MX_CI_EXPORT,
			MX_CI_TABS,
			MX_CI_OVERVIEW_GRID,
			MX_CI_STREAMS,
			MX_CI_FINDINGS,
			MX_CI_TYPE_FILTER,
			MX_CI_TREE,
			MX_CI_MEMBER_GRID,
			MX_CI_BODY_GRID,
			MX_CI_IL,
			MX_CI_EH,
			MX_CI_BODY_IN_HEX,
			MX_CI_COPY_IL,
			MX_CI_TABLE_LIST,
			MX_CI_ROWS,
			MX_CI_ROW_IN_HEX,
			MX_CI_HEAP,
			MX_CI_HEAP_FILTER,
			MX_CI_HEAP_TABLE,
			MX_CI_ASSEMBLY_REFS,
			MX_CI_IMPORTS,
			MX_CI_RESOURCES,
			MX_CI_RESOURCE_ENTRIES,
			MX_CI_SAVE_RESOURCE,
			MX_CI_RESOURCE_IN_HEX,
			MX_CI_ATTRIBUTE_FILTER,
			MX_CI_ATTRIBUTES,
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
		 * Gets the decoded .NET data.
		 *
		 * \return Returns the decoder.
		 **/
		const CPeDotNet &												DotNet() const { return m_dnNet; }

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selection.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary report.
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

		/** A namespace in the tree. */
		struct MX_NAMESPACE {
			std::wstring												wsName;										/**< The name (empty for the global namespace). */
			std::vector<uint32_t>										vTypes;										/**< The top-level TypeDef rows, sorted by name. */
		};

		/** An entry of a heap. */
		struct MX_HEAP_ENTRY {
			uint32_t													ui32Offset = 0;								/**< The offset (index) in the heap. */
			uint32_t													ui32Size = 0;								/**< The size in bytes. */
			std::wstring												wsValue;									/**< The value as text. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The decoder. */
		CPeDotNet														m_dnNet;
		/** The namespaces. */
		std::vector<MX_NAMESPACE>										m_vNamespaces;
		/** The nested TypeDef rows of each TypeDef row. */
		std::vector<std::vector<uint32_t>>								m_vNested;
		/** The signature of each MethodDef row. */
		std::vector<std::wstring>										m_vMethodText;
		/** The text of each Field row. */
		std::vector<std::wstring>										m_vFieldText;
		/** The expanded tree nodes. */
		std::set<uint32_t>												m_sExpanded;
		/** The tree filter (lower case). */
		std::wstring													m_wsTypeFilter;
		/** The selected tree node. */
		uint32_t														m_ui32Node = 0;
		/** The body of the selected method. */
		CPeDotNet::MX_METHOD_BODY										m_mbBody;
		/** The instructions of the selected method. */
		std::vector<CPeDotNet::MX_INSTRUCTION>							m_vIl;
		/** The selected table. */
		uint8_t															m_ui8Table = CPeDotNet::MX_T_TYPEDEF;
		/** The shown heap (MX_HEAP). */
		uint32_t														m_ui32Heap = MX_H_STRINGS;
		/** The entries of the shown heap. */
		std::vector<MX_HEAP_ENTRY>										m_vHeap;
		/** The heap filter (lower case). */
		std::wstring													m_wsHeapFilter;
		/** The attribute filter (lower case). */
		std::wstring													m_wsAttributeFilter;
		/** All custom attributes. */
		std::vector<CPeDotNet::MX_ATTRIBUTE>							m_vAttributes;
		/** The selected resource, or SIZE_MAX. */
		size_t															m_sResource = SIZE_MAX;
		/** The target framework from TargetFrameworkAttribute. */
		std::wstring													m_wsFramework;
		/** The message shown on the current tab. */
		CSecureWString													m_swsMessage;
		/** True if m_swsMessage is an error. */
		bool															m_bMessageError = false;
		/** The labels drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;
		/** True while controls are being filled. */
		bool															m_bUpdating = false;

		/** CLI Header in Hex. */
		CWidget *														m_pwHeaderInHex = nullptr;
		/** Export. */
		CWidget *														m_pwExport = nullptr;
		/** The tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The overview. */
		CPePropertyGrid *												m_ppgOverview = nullptr;
		/** The streams. */
		CPeTable *														m_ptStreams = nullptr;
		/** The findings. */
		CPeTable *														m_ptFindings = nullptr;
		/** The type filter. */
		CWidget *														m_pwTypeFilter = nullptr;
		/** The namespace/type/member tree. */
		CPeTable *														m_ptTree = nullptr;
		/** The details of the selected node. */
		CPePropertyGrid *												m_ppgMember = nullptr;
		/** The method body header. */
		CPePropertyGrid *												m_ppgBody = nullptr;
		/** The IL. */
		CPeTable *														m_ptIl = nullptr;
		/** The exception clauses. */
		CPeTable *														m_ptEh = nullptr;
		/** Body in Hex and Copy IL. */
		CWidget *														m_pwBodyButtons[2] = {};
		/** The table list. */
		CPeTable *														m_ptTableList = nullptr;
		/** The rows of the selected table. */
		CPeTable *														m_ptRows = nullptr;
		/** Row in Hex. */
		CWidget *														m_pwRowInHex = nullptr;
		/** The heap drop-down. */
		CWidget *														m_pwHeap = nullptr;
		/** The heap filter. */
		CWidget *														m_pwHeapFilter = nullptr;
		/** The heap entries. */
		CPeTable *														m_ptHeap = nullptr;
		/** The assembly references. */
		CPeTable *														m_ptAssemblyRefs = nullptr;
		/** The P/Invoke imports. */
		CPeTable *														m_ptImports = nullptr;
		/** The manifest resources. */
		CPeTable *														m_ptResources = nullptr;
		/** The entries of the selected .resources file. */
		CPeTable *														m_ptResourceEntries = nullptr;
		/** Save Resource and Resource in Hex. */
		CWidget *														m_pwResourceButtons[2] = {};
		/** The attribute filter. */
		CWidget *														m_pwAttributeFilter = nullptr;
		/** The custom attributes. */
		CPeTable *														m_ptAttributes = nullptr;

		/** The message card shown when there is no CLI header. */
		LSW_RECT														m_rMessageCard = {};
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
		 * Builds the namespace list, the nesting lists, and the member texts.
		 **/
		void															BuildModel();

		/**
		 * Fills the Overview tab.
		 **/
		void															FillOverview();

		/**
		 * Fills the type tree.
		 **/
		void															FillTree();

		/**
		 * Fills the details of the selected tree node.
		 **/
		void															UpdateMember();

		/**
		 * Fills the table list.
		 **/
		void															FillTableList();

		/**
		 * Fills the rows of the selected table.
		 **/
		void															FillRows();

		/**
		 * Reads the entries of the shown heap and fills the heap table.
		 *
		 * \param _bReload True to read the heap again.
		 **/
		void															FillHeap( bool _bReload );

		/**
		 * Fills the References tab.
		 **/
		void															FillReferences();

		/**
		 * Fills the Resources tab.
		 **/
		void															FillResources();

		/**
		 * Fills the entries of the selected resource.
		 **/
		void															FillResourceEntries();

		/**
		 * Fills the Attributes tab.
		 **/
		void															FillAttributes();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Selects a token in the type tree (expanding its parents).
		 *
		 * \param _ui32Token A TypeDef, MethodDef, Field, Property, or Event token.
		 * \return Returns true if the token was found.
		 **/
		bool															SelectToken( uint32_t _ui32Token );

		/**
		 * Follows an IL instruction: selects a branch target, or shows the method, field, or type that the operand names.
		 *
		 * \param _sIndex The instruction.
		 **/
		void															FollowInstruction( size_t _sIndex );

		/**
		 * Gets the tree node of a token.
		 *
		 * \param _ui32Token The token.
		 * \return Returns the node ID, or 0.
		 **/
		static uint32_t													NodeOfToken( uint32_t _ui32Token );

		/**
		 * Determines whether a member matches the type filter.
		 *
		 * \param _ui32Node The node.
		 * \return Returns true if the filter is empty or the node's text contains it.
		 **/
		bool															NodeMatches( uint32_t _ui32Node ) const;

		/**
		 * Determines whether a type or anything inside it matches the type filter.
		 *
		 * \param _ui32Type The TypeDef row.
		 * \param _ui32Depth The recursion depth.
		 * \return Returns true if the type is shown.
		 **/
		bool															TypeVisible( uint32_t _ui32Type, uint32_t _ui32Depth ) const;

		/**
		 * Gets the text of a tree node.
		 *
		 * \param _ui32Node The node.
		 * \return Returns the text.
		 **/
		std::wstring													NodeText( uint32_t _ui32Node ) const;

		/**
		 * Gets the IL of the selected method as text.
		 *
		 * \return Returns the listing.
		 **/
		CSecureWString													IlText() const;

		/**
		 * Gets the IL of a method as text.
		 *
		 * \param _ui32Method The MethodDef row.
		 * \return Returns the listing, or an explanation.
		 **/
		std::wstring													MethodIlText( uint32_t _ui32Method ) const;

		/**
		 * Gets the default value of a field, parameter, or property.
		 *
		 * \param _ui32Token The token.
		 * \return Returns the value, or an empty string.
		 **/
		std::wstring													ConstantText( uint32_t _ui32Token ) const;

		/**
		 * Builds an export.
		 *
		 * \param _ui32Format The format (MX_EXPORT).
		 * \return Returns the text.
		 **/
		CSecureWString													ExportText( uint32_t _ui32Format ) const;

		/**
		 * Asks for a file and exports.
		 **/
		void															Export();

		/**
		 * Asks for a file and saves the selected resource.
		 **/
		void															SaveResource();

		/**
		 * Shows a table's context menu.
		 *
		 * \param _ptTable The table.
		 * \param _iX The screen X (-1 for the keyboard).
		 * \param _iY The screen Y (-1 for the keyboard).
		 * \return Returns true if the menu was handled.
		 **/
		bool															TableMenu( CPeTable * _ptTable, INT _iX, INT _iY );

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
		 * Sets the message shown on the current tab.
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
