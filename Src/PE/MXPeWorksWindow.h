#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXStringDecoder.h"
#include "MXPeFileView.h"
#include "MXPeObject.h"
#include "MXPeStructs.h"

#include <ImageList/LSWImageList.h>
#include <Images/LSWBitmap.h>
#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>
#include <StatusBar/LSWStatusBar.h>
#include <Tab/LSWTab.h>
#include <TreeListView/LSWTreeListView.h>

using namespace lsw;

namespace mx {

	class CPeWorksWindow : public lsw::CMainWindow {
	public :
		CPeWorksWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CPeWorksWindow();


		// == Enumerations.
		// Images.
		enum MX_IMAGES {
			MX_I_OPENFILE,
			MX_I_CLOSE,
			MX_I_BACK,
			MX_I_FORWARD,
			MX_I_OVERVIEW,
			MX_I_STRUCTURE,
			MX_I_SECTIONS,
			MX_I_IMPORTS,
			MX_I_EXPORTS,
			MX_I_RESOURCES,
			MX_I_STRINGS,
			MX_I_SIGNATURES,
			MX_I_DOTNET,
			MX_I_VALIDATION,
			MX_I_ADDRESS,
			MX_I_COFF,
			MX_I_COMPARISON,
			MX_I_HEX,
			MX_I_COPY,
			MX_I_EXPAND,
			MX_I_COLLAPSE,

			MX_I_TOTAL,
		};

		// Menus.
		enum MX_MENUS {
			MX_M_CONTEXT_MENU				= 100,
		};


		// == Functions.
		// Loads a file.
		bool								LoadFile( const wchar_t * _pwcFile );

		// Gets the base tab control.
		CTab *								GetTab() const;

		// WM_INITDIALOG.
		virtual LSW_HANDLED					InitDialog() override;

		// WM_COMMAND from control.
		virtual LSW_HANDLED					Command( WORD _wCtrlCode, WORD _Id, CWidget * _pwSrc ) override;

		// WM_COMMAND from menu.
		virtual LSW_HANDLED					MenuCommand( WORD _Id ) override { return Command( 0, _Id, nullptr ); }

		// WM_CLOSE.
		virtual LSW_HANDLED					Close() override;

		// WM_ERASEBKGND.
		virtual LSW_HANDLED					EraseBkgnd( HDC _hDc ) override;

		/**
		 * Handles WM_INITMENUPOPUP.  Enables, disables, and checks the menu items.
		 *
		 * \param _hMenu The menu.
		 * \param _wPos The position of the menu.
		 * \param _bIsWindowMenu TRUE for the window menu.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED					InitMenuPopup( HMENU _hMenu, WORD _wPos, BOOL _bIsWindowMenu ) override;

		/**
		 * Handles TBN_GETINFOTIPW: supplies the tooltips of the toolbar buttons.  The text is decrypted only when it is needed.
		 *
		 * \param _pgitTip The notification data.  iItem is the command ID of the button.
		 * \return Returns LSW_H_HANDLED if text was supplied.
		 **/
		virtual LSW_HANDLED					TbnGetInfoTip( LPNMTBGETINFOTIPW _pgitTip ) override;

		/**
		 * Called when the selected tab changes.
		 *
		 * \param _pwTab The tab control.
		 * \param _iTab The new tab.
		 * \param _lpnHdr The notification header.
		 **/
		virtual void						TabSelChanged( CWidget * _pwTab, int _iTab, LPNMHDR _lpnHdr ) override;

		/**
		 * Called when the mouse enters a tab.
		 * 
		 * \param _iIdx The tab the mouse began to hover over.
		 **/
		virtual void						TabMouseEnterTab( INT _iIdx ) override;

		/**
		 * Called when the mouse leaves a tab.
		 * 
		 * \param _iIdx INdex of the tab the mouse left.
		 **/
		virtual void						TabMouseLeftTab( INT _iIdx ) override;

		// Translate a child's tooltip text.
		virtual std::wstring				TranslateTooltip( const std::string &_sText ) override { 
			return CStringDecoder::DecodeToWString( _sText.c_str(), _sText.size() );
		}

		// Gets the status bar.
		CStatusBar *						StatusBar();

		// Gets the status bar.
		const CStatusBar *					StatusBar() const;

		// Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
		virtual const LSW_RECT				VirtualClientRect( const CWidget * pwChild ) const override;

		// Prepares to create the window.  Creates the atom if necessary.
		static void							PreparePeWorks();

		// Closes down the PE Works library.
		static void							ShutDown();

		/**
		 * Draws a toolbar icon: a glyph of Segoe MDL2 Assets (or of Segoe UI Symbol when that font is missing, as on Windows 7), or a short
		 *	text, as a premultiplied 32-bit bitmap.
		 *
		 * \param _wcGlyph The Segoe MDL2 Assets glyph, or 0 to draw _wsText.
		 * \param _wcFallback The Segoe UI Symbol glyph.
		 * \param _wsText The text drawn when _wcGlyph is 0.
		 * \param _crColor The color.
		 * \param _iSize The width and height in pixels.
		 * \return Returns the bitmap, which the caller must delete, or NULL.
		 **/
		static HBITMAP						GlyphBitmap( wchar_t _wcGlyph, wchar_t _wcFallback, const std::wstring &_wsText, COLORREF _crColor, int _iSize );

		/**
		 * Determines whether a font is installed.
		 *
		 * \param _wsFace The face name.
		 * \return Returns true if the font is installed.
		 **/
		static bool							FontInstalled( const std::wstring &_wsFace );


	protected :
		// == Types.
		// A tab.
		struct MX_TAB {
			CTreeListView *					ptWidget;				// The CTreeListView pointer.
			CPeObject *						ppoPeObject;			// The PE file.
			CPeFileView *					pfvView;				// The view of the file (the widget of the tab).
			std::vector<uint32_t>			vHistory;				// The pages shown, oldest first.
			size_t							sHistory;				// The position of the shown page in vHistory.
		};

		// == Members.
		// Image list.
		CImageList							m_iImages;
		// Image mapping.
		INT									m_iImageMap[MX_I_TOTAL];
		// Tabs.
		std::vector<MX_TAB>					m_vTabs;
		// True while a page is shown by Back or Forward.
		bool								m_bHistoryNav = false;

		// The main window class.
		static ATOM							m_aAtom;


		// == Functions.
		/**
		 * Gets the index of the current tab.
		 *
		 * \return Returns the index of the current tab, or SIZE_MAX if there is none.
		 **/
		size_t								CurrentTabIndex() const;

		/**
		 * Gets the view of the current tab.
		 *
		 * \return Returns the view of the current tab, or nullptr if there is none.
		 **/
		CPeFileView *						CurrentView() const;

		/**
		 * Shows a page in the current tab.
		 *
		 * \param _ui32Page The page (CPeFileView::MX_PAGES).
		 **/
		void								ShowPage( uint32_t _ui32Page );

		/**
		 * Records a page change in the history of the tab that owns a view.
		 *
		 * \param _pfvView The view whose page changed.
		 **/
		void								PageChanged( CPeFileView * _pfvView );

		/**
		 * Moves back or forward through the page history of the current tab.
		 *
		 * \param _iDelta -1 for Back, 1 for Forward.
		 **/
		void								GoHistory( int _iDelta );

		/**
		 * Determines whether the current tab can move back or forward.
		 *
		 * \param _iDelta -1 for Back, 1 for Forward.
		 * \return Returns true if there is a page in that direction.
		 **/
		bool								CanGoHistory( int _iDelta ) const;

		/**
		 * Opens the current file in Deus Hex Machina.
		 **/
		void								OpenInHex();

		/**
		 * Closes a tab.
		 *
		 * \param _sIdx The index of the tab.
		 **/
		void								CloseTab( size_t _sIdx );

		/**
		 * Closes every tab.
		 **/
		void								CloseAllTabs();

		/**
		 * Updates the toolbar buttons and the status bar to match the current tab and page.
		 **/
		void								UpdateToolbar();

		/**
		 * Copies the current page as text (the Overview page, or every row of the PE Structure page).
		 *
		 * \return Returns true if anything was copied.
		 **/
		bool								CopyPage();

		/**
		 * Determines whether the PE Structure page of the current tab is shown.
		 *
		 * \return Returns true if the PE Structure page of the current tab is shown.
		 **/
		bool								StructureShown() const;

		/**
		 * Performs an action of the Sections page on a section of the current tab.
		 *
		 * \param _ui32Action The action (CPeSectionsPage::MX_ACTIONS).
		 * \param _sSection The index of the section.
		 **/
		void								SectionAction( uint32_t _ui32Action, size_t _sSection );

		/**
		 * Shows the header of a section on the PE Structure page of the current tab and selects it.
		 *
		 * \param _sSection The index of the section.
		 * \return Returns true if the header was found.
		 **/
		bool								ShowSectionInStructure( size_t _sSection );

		/**
		 * Opens the file of the current tab in Deus Hex Machina and selects the raw data of a section.
		 *
		 * \param _sSection The index of the section.
		 * \return Returns true if the data was selected.
		 **/
		bool								OpenSectionInHex( size_t _sSection );

		/**
		 * Opens the file of a PE object in Deus Hex Machina and selects bytes.
		 *
		 * \param _ppoPe The PE object.
		 * \param _ui64Offset The file offset of the first byte.
		 * \param _ui64Size The number of bytes (clamped to the file; at least 1).
		 * \return Returns true if the bytes were selected.
		 **/
		bool								OpenInHex( const CPeObject * _ppoPe, uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Opens the file of a PE object in the disassembler (unless it is open there already) and moves the caret to the address at
		 *	which a byte of the file is seen.  Files whose machine the disassembler does not decode are opened in Deus Hex Machina instead,
		 *	after the user is told why.
		 *
		 * \param _ppoPe The PE object.
		 * \param _ui64Offset The file offset of the byte.
		 * \param _ui64Size The number of bytes to select if the file is opened in Deus Hex Machina instead.
		 * \param _bFunction If true and the analysis did not find code at the address, a function is marked there.
		 * \return Returns true if the place was shown.
		 **/
		bool								OpenInDisassembler( const CPeObject * _ppoPe, uint64_t _ui64Offset, uint64_t _ui64Size, bool _bFunction );

		/**
		 * Finds an item of the PE Structure tree of a tab by its file offset and text, then switches to the PE Structure page and selects it.
		 *
		 * \param _sTab The index of the tab.
		 * \param _lpOffset The file offset stored with the item.
		 * \param _sColumn The column whose text must match.
		 * \param _wsText The text the column must hold, or an empty string to match the first item with the offset.
		 * \return Returns true if the item was found.
		 **/
		bool								SelectInStructure( size_t _sTab, LPARAM _lpOffset, size_t _sColumn, const std::wstring &_wsText );

		/**
		 * Performs an action of the Imports page on a function of the current tab.
		 *
		 * \param _ui32Action The action (CPeImportsPage::MX_ACTIONS).
		 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
		 **/
		void								ImportAction( uint32_t _ui32Action, size_t _sFunction );

		/**
		 * Shows the descriptor of an imported function on the PE Structure page of the current tab and selects it.
		 *
		 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
		 * \return Returns true if the descriptor was found.
		 **/
		bool								ShowImportInStructure( size_t _sFunction );

		/**
		 * Opens the file of the current tab in Deus Hex Machina and selects the IAT entry of an imported function.
		 *
		 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
		 * \return Returns true if the entry was selected.
		 **/
		bool								OpenImportIatInHex( size_t _sFunction );

		/**
		 * Performs an action of the Exports page on an entry of the current tab.
		 *
		 * \param _ui32Action The action (CPeExportsPage::MX_ACTIONS).
		 * \param _sEntry The EAT index of the entry.
		 **/
		void								ExportAction( uint32_t _ui32Action, size_t _sEntry );

		/**
		 * Follows the forwarder of an export of the current tab to the export it finally names, opens that module in PE Works, and selects
		 *	the export.  Failures (missing modules or exports, API sets, architecture mismatches, and circular chains) are reported to the user.
		 *
		 * \param _sEntry The EAT index of the forwarded entry.
		 * \return Returns true if the forwarder was resolved.
		 **/
		bool								ResolveForwarder( size_t _sEntry );

		/**
		 * Performs an action of the Dependencies page of the current tab.
		 *
		 * \param _ui32Action The action (CPeDependenciesPage::MX_ACTIONS).
		 * \param _wsPath The file of the module.
		 * \param _ui32Descriptor The index of the import descriptor in CPeObject::ImportModules() (for MX_A_GO_TO_IMPORTS).
		 **/
		void								DependencyAction( uint32_t _ui32Action, const std::wstring &_wsPath, uint32_t _ui32Descriptor );

		/**
		 * Performs an action of the Data Directories page on an entry of the current tab.
		 *
		 * \param _ui32Action The action (CPeDataDirectoriesPage::MX_ACTIONS).
		 * \param _sEntry The index of the data directory.
		 **/
		void								DataDirectoryAction( uint32_t _ui32Action, size_t _sEntry );

		/**
		 * Performs an action of the Resources page.
		 *
		 * \param _ui32Action The action (CPeResourcesPage::MX_ACTIONS).
		 * \param _ui64Offset The file offset (the lParam of a PE Structure item, or the start of the bytes to select).
		 * \param _ui64Size The number of bytes to select.
		 * \param _wsPath The file to open (MX_A_OPEN_FILE).
		 **/
		void								ResourceAction( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size, const std::wstring &_wsPath );

		/**
		 * Performs an action of the Relocations page.
		 *
		 * \param _ui32Action The action (CPeRelocationsPage::MX_ACTIONS).
		 * \param _ui64Offset The file offset (the lParam of a PE Structure item, or the start of the bytes to select).
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								RelocationAction( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Performs an action of the Exception Table page.
		 *
		 * \param _ui32Action The action (CPeExceptionsPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, PE Structure lParam, or section index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								ExceptionAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Load Configuration page.
		 *
		 * \param _ui32Action The action (CPeLoadConfigPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, PE Structure lParam, section index, RVA, or import index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								LoadConfigAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Debug Information page.
		 *
		 * \param _ui32Action The action (CPeDebugPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, PE Structure lParam, or section index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								DebugAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Thread Local Storage page.
		 *
		 * \param _ui32Action The action (CPeTlsPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, PE Structure lParam, section index, or RVA.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								TlsAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Disassembly page.
		 *
		 * \param _ui32Action The action (CPeDisassemblyPage::MX_ACTIONS).
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The number of bytes.
		 **/
		void								DisassemblyAction( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Performs an action of the Strings page.
		 *
		 * \param _ui32Action The action (CPeStringsPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, section index, import index, or export index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								StringsAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Digital Signatures page.
		 *
		 * \param _ui32Action The action (CPeSignaturesPage::MX_ACTIONS).
		 * \param _ui64Value The file offset.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								SignaturesAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Entropy page.
		 *
		 * \param _ui32Action The action (CPeEntropyPage::MX_ACTIONS).
		 * \param _ui64Value The file offset or section index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								EntropyAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Rich Header page.
		 *
		 * \param _ui32Action The action (CPeRichHeaderPage::MX_ACTIONS).
		 * \param _ui64Value The file offset.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								RichHeaderAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the .NET Inspector page.
		 *
		 * \param _ui32Action The action (CPeDotNetPage::MX_ACTIONS).
		 * \param _ui64Value The file offset.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								DotNetAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Validation page.
		 *
		 * \param _ui32Action The action (CPeValidationPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, or the related page (CPeValidation::MX_PAGE).
		 * \param _ui64Size The number of bytes to select, or the target on the related page.
		 **/
		void								ValidationAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the Address Converter page.
		 *
		 * \param _ui32Action The action (CPeAddressConverterPage::MX_ACTIONS).
		 * \param _ui64Value The file offset or section index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								AddressAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the COFF Inspector page.
		 *
		 * \param _ui32Action The action (CPeCoffPage::MX_ACTIONS).
		 * \param _ui64Value The file offset, section index, or RVA.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								CoffAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Performs an action of the File Comparison page.
		 *
		 * \param _ui32Action The action (CPeComparePage::MX_ACTIONS).
		 * \param _ui64Value The file offset or section index.
		 * \param _ui64Size The number of bytes to select.
		 **/
		void								CompareAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size );

		/**
		 * Shows a file in PE Works, selecting its tab if it is already open and opening it otherwise.
		 *
		 * \param _wsPath The file.
		 * \return Returns the index of the file's tab, or SIZE_MAX if it could not be opened.
		 **/
		size_t								OpenInPeWorks( const std::wstring &_wsPath );

		/**
		 * Sets the status-bar parts to fit the width of the window.
		 **/
		void								UpdateStatusParts();

		// Fills a tree-list with the associated PE object's information.
		bool								FillTree( MX_TAB &_tTab );

		// Decodes a DOS header to a given parent.
		bool								AddDosHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_DOS_HEADER &_dhHeader, uint64_t _uiStructOffset );

		// Decodes a DOS stub to a given parent.
		bool								AddDosStub( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<uint8_t> &_vStub, uint64_t _uiStructOffset );

		// Decodes a COFF header to a given parent.
		bool								AddCoffHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_HEADER &_chHeader, uint64_t _uiStructOffset );

		// Decodes a PE header to a given parent.
		bool								AddOptHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_WINDOW_OPT &_cwoHeader, const mx::CPeObject &_poPeObject, uint64_t _uiImageBase, uint64_t _uiStructOffset );

		// Decodes a PE 32 header to a given parent.
		bool								AddPe32Header( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_WINDOWS_PE32 &_cwpHeader, uint64_t _uiStructOffset );

		// Decodes a PE 64 header to a given parent.
		bool								AddPe64Header( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_WINDOWS_PE64 &_cwpHeader, uint64_t _uiStructOffset );

		// Decodes an array of data directories.
		bool								AddDataDirectories( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<MX_DATA_DIRECTORY> &_vDataDirs, const mx::CPeObject &_poPeObject, uint64_t _uiImageBase, uint64_t _uiStructOffset );

		// Decodes a data directory.
		bool								AddDataDirectory( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_DATA_DIRECTORY &_ddDir, const mx::CPeObject &_poPeObject, uint64_t _uiImageBase, uint64_t _uiStructOffset );

		// Decodes an array of MX_IMAGE_SECTION_HEADER objects.
		bool								AddSectionHeaders( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<MX_IMAGE_SECTION_HEADER> &_vHeaders, uint64_t _uiImageBase, uint64_t _uiStructOffset );

		// Decodes an MX_IMAGE_SECTION_HEADER object.
		bool								AddSectionHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_SECTION_HEADER &_ishHeader, uint64_t _uiImageBase, uint64_t _uiStructOffset );

		// Decodes exports.
		bool								AddExports( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject );

		// Decodes an MX_IMAGE_EXPORT_DIRECTORY object.
		bool								AddExportDesc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject );

		// Decodes an MX_IMAGE_IMPORT_DESCRIPTOR object.
		bool								AddImportDesc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_IMPORT_DESCRIPTOR &_iidDesc, const mx::CPeObject &_poPeObject, uint64_t _uiStructOffset );

		// Decodes an MX_IMAGE_IMPORT_DESCRIPTOR object.
		bool								AddResourceDesc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_RESOURCE_DIRECTORY &_irdDesc, const mx::CPeObject &_poPeObject, uint64_t _uiStructOffset );

		// Decodes the relocation table.
		bool								AddReloc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<CPeObject::MX_BASE_RELOC> &_vRelocs, const mx::CPeObject &_poPeObject );

		// Decodes the relocation offsets.
		bool								AddReloc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_BASE_RELOC &_brRelocs, const mx::CPeObject &_poPeObject, uint64_t _uiStructOffset );

		// Decodes exported functions.
		bool								AddExportedFunctions( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject );

		// Decodes exported functions.
		bool								AddExportedFunctions( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject, const std::vector<CPeObject::MX_EXPORT> &_vList );

		// Decodes all imports.
		bool								AddImportedFuncs( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject );

		// Decodes imports from a given import directory.
		bool								AddImportedFuncs( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, uint32_t _uiImportDir, const mx::CPeObject &_poPeObject );

		// Decodes an import.
		bool								AddImport( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_IMPORT &_iImport, const mx::CPeObject &_poPeObject );

		// Decodes the resource tree.
		bool								AddResourceTree( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject );

		// Decodes the resource tree.
		bool								AddResourceTree( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_RESOURCE_DIRECTORY * _pirdDesc, uint32_t _uiSectionIndex, const mx::CPeObject &_poPeObject, uint32_t _uiLevel );

		// Decodes the resource tree.
		bool								AddResourceTree( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * _pirdeEntry, uint32_t _uiSectionIndex, const mx::CPeObject &_poPeObject, uint32_t _uiLevel );

		// Decodes an RT_STRING resource.
		bool								DecodeString( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject );

		// Decodes an RT_VERSION resource.
		bool								DecodeVersion( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject );

		// Creates a StringFileInfo\LAND_CODEPAGE\%S string.
		CSecureWString						CreateStringFileInfoString( WORD _wLang, WORD _wCodePage, const char * _pcEncodedString, size_t _sLen );

		// Decodes an RT_MANIFEST resource.
		bool								DecodeManifest( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject );

		// Creates a resource name string given a directory stack.
		CSecureWString						CreateResourceNameString( const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject );

		// WM_CONTEXTMENU.
		virtual LSW_HANDLED					ContextMenu( CWidget * _pwControl, INT _iX, INT _iY );

		// Informs tha a child tab closed one of it headers.
		virtual void						ChildTabClosed( CWidget * _pwChild, INT _iTab );

		// Copies all of the given field in the current tab.
		bool								CopyAny( INT _iIdx, bool _bCopyHidden = false );

		// Copies all of the Field fields in the current tab.
		bool								CopyField( bool _bCopyHidden = false );

		// Copies all of the Value fields in the current tab.
		bool								CopyValue( bool _bCopyHidden = false );

		// Copies all of the Offset fields in the current tab.
		bool								CopyOffset( bool _bCopyHidden = false );

		// Copies all of the Raw Bytes fields in the current tab.
		bool								CopyBytes( bool _bCopyHidden = false );

		// Copies all of the Description fields in the current tab.
		bool								CopyDesc( bool _bCopyHidden = false );

		// Copies all of the fields in the current tab.
		bool								CopyAll( bool _bCopyHidden = false );

		// Copies all of the Field and Value fields in the format "Field: Format".
		bool								CopyFieldValue( bool _bCopyHidden = false );

		// Does the current tab has any selected fields with children that are unexpanded?
		bool								CurTabAnySelectedHasUnexpandedChildren() const {
			CTab * ptTab = GetTab();
			if ( !ptTab ) { return false; }

			int iSel = ptTab->GetCurSel();
			if ( iSel >= m_vTabs.size() ) { return false; }
			if ( !m_vTabs[iSel].ptWidget ) { return false; }
			return m_vTabs[iSel].ptWidget->AnySelectedHasUnexpandedChildren();
		}

		// Does the current tab has any selected fields with children that are expanded?
		bool								CurTabAnySelectedHasExpandedChildren() const {
			CTab * ptTab = GetTab();
			if ( !ptTab ) { return false; }

			int iSel = ptTab->GetCurSel();
			if ( iSel >= m_vTabs.size() ) { return false; }
			if ( !m_vTabs[iSel].ptWidget ) { return false; }
			return m_vTabs[iSel].ptWidget->AnySelectedHasExpandedChildren();
		}

		// Does the current tab has any fields with children that are unexpanded?
		bool								CurTabAnyHasUnexpandedChildren() const {
			CTab * ptTab = GetTab();
			if ( !ptTab ) { return false; }

			int iSel = ptTab->GetCurSel();
			if ( iSel >= m_vTabs.size() ) { return false; }
			if ( !m_vTabs[iSel].ptWidget ) { return false; }
			return m_vTabs[iSel].ptWidget->AnyHasUnexpandedChildren();
		}

		// Does the current tab has any fields with children that are expanded?
		bool								CurTabAnyHasExpandedChildren() const {
			CTab * ptTab = GetTab();
			if ( !ptTab ) { return false; }

			int iSel = ptTab->GetCurSel();
			if ( iSel >= m_vTabs.size() ) { return false; }
			if ( !m_vTabs[iSel].ptWidget ) { return false; }
			return m_vTabs[iSel].ptWidget->AnyHasExpandedChildren();
		}

		// Expands selected items in the current tab.
		void								CurTabExpandSelected() const {
			CTab * ptTab = GetTab();
			if ( ptTab ) {
				int iSel = ptTab->GetCurSel();
				if ( iSel < m_vTabs.size() ) {
					if ( m_vTabs[iSel].ptWidget ) {
						m_vTabs[iSel].ptWidget->ExpandSelected();
					}
				}
			}
		}

		// Expands all items in the current tab.
		void								CurTabExpandAll() const {
			CTab * ptTab = GetTab();
			if ( ptTab ) {
				int iSel = ptTab->GetCurSel();
				if ( iSel < m_vTabs.size() ) {
					if ( m_vTabs[iSel].ptWidget ) {
						m_vTabs[iSel].ptWidget->ExpandAll();
					}
				}
			}
		}

		// Collapses selected items in the current tab.
		void								CurTabCollapseSelected() const {
			CTab * ptTab = GetTab();
			if ( ptTab ) {
				int iSel = ptTab->GetCurSel();
				if ( iSel < m_vTabs.size() ) {
					if ( m_vTabs[iSel].ptWidget ) {
						m_vTabs[iSel].ptWidget->CollapseSelected();
					}
				}
			}
		}

		// Collapses alls items in the current tab.
		void								CurTabCollapseAll() const {
			CTab * ptTab = GetTab();
			if ( ptTab ) {
				int iSel = ptTab->GetCurSel();
				if ( iSel < m_vTabs.size() ) {
					if ( m_vTabs[iSel].ptWidget ) {
						m_vTabs[iSel].ptWidget->CollapseAll();
					}
				}
			}
		}

	};

}	// namespace mx
