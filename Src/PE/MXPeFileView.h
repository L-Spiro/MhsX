#pragma once

#include "MXPeAddressConverterPage.h"
#include "MXPeCoffPage.h"
#include "MXPeComparePage.h"
#include "MXPeControls.h"
#include "MXPeDataDirectoriesPage.h"
#include "MXPeDebugPage.h"
#include "MXPeDependenciesPage.h"
#include "MXPeDisassemblyPage.h"
#include "MXPeDotNetPage.h"
#include "MXPeEntropyPage.h"
#include "MXPeExceptionsPage.h"
#include "MXPeExportsPage.h"
#include "MXPeImportsPage.h"
#include "MXPeLoadConfigPage.h"
#include "MXPeObject.h"
#include "MXPeOverviewPage.h"
#include "MXPeRelocationsPage.h"
#include "MXPeResourcesPage.h"
#include "MXPeRichHeaderPage.h"
#include "MXPeSectionsPage.h"
#include "MXPeSignaturesPage.h"
#include "MXPeStringsPage.h"
#include "MXPeTlsPage.h"
#include "MXPeValidationPage.h"

#include <TreeListView/LSWTreeListView.h>

namespace mx {

	/**
	 * The view of one PE file in PE Works (the contents of one tab): a list of pages on the left and the selected page on the right.
	 **/
	class CPeFileView : public CPeControl {
	public :
		CPeFileView( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeFileView();


		// == Enumerations.
		/** The pages, in the order they are listed. */
		enum MX_PAGES : uint32_t {
			MX_P_OVERVIEW,												/**< The Overview page. */
			MX_P_STRUCTURE,												/**< The PE Structure page (the tree of every field). */
			MX_P_SECTIONS,												/**< Sections. */
			MX_P_DATA_DIRECTORIES,										/**< Data directories. */
			MX_P_IMPORTS,												/**< Imports. */
			MX_P_EXPORTS,												/**< Exports. */
			MX_P_DEPENDENCIES,											/**< Dependencies. */
			MX_P_RELOCATIONS,											/**< Relocations. */
			MX_P_RESOURCES,												/**< Resources. */
			MX_P_STRINGS,												/**< Strings. */
			MX_P_ENTROPY,												/**< Entropy analysis. */
			MX_P_DISASSEMBLY,											/**< Disassembly. */
			MX_P_EXCEPTIONS,											/**< The exception directory. */
			MX_P_TLS,													/**< TLS. */
			MX_P_LOAD_CONFIG,											/**< The load configuration. */
			MX_P_DEBUG,													/**< Debug information. */
			MX_P_SIGNATURES,											/**< Digital signatures. */
			MX_P_RICH_HEADER,											/**< The Rich header. */
			MX_P_DOTNET,												/**< The .NET inspector. */
			MX_P_ADDRESS_CONVERTER,										/**< The address converter. */
			MX_P_COMPARISON,											/**< File comparison. */
			MX_P_VALIDATION,											/**< Validation. */
			MX_P_COFF,													/**< The COFF inspector. */
			MX_P_TOTAL
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_NAV													= 10,						/**< The page list. */
			MX_CI_OVERVIEW,																			/**< The Overview page. */
			MX_CI_TREE,																				/**< The PE Structure tree. */
			MX_CI_SECTIONS,																			/**< The Sections page. */
			MX_CI_IMPORTS,																			/**< The Imports page. */
			MX_CI_EXPORTS,																			/**< The Exports page. */
			MX_CI_DEPENDENCIES,																		/**< The Dependencies page. */
			MX_CI_DATA_DIRECTORIES,																	/**< The Data Directories page. */
			MX_CI_RESOURCES,																		/**< The Resources page. */
			MX_CI_RELOCATIONS,																		/**< The Relocations page. */
			MX_CI_EXCEPTIONS,																		/**< The Exception Table page. */
			MX_CI_LOAD_CONFIG,																		/**< The Load Configuration page. */
			MX_CI_DEBUG,																			/**< The Debug Information page. */
			MX_CI_TLS,																				/**< The Thread Local Storage page. */
			MX_CI_DISASSEMBLY,																		/**< The Disassembly page. */
			MX_CI_STRINGS,																			/**< The Strings page. */
			MX_CI_SIGNATURES,																		/**< The Digital Signatures page. */
			MX_CI_ENTROPY,																			/**< The Entropy page. */
			MX_CI_RICH_HEADER,																		/**< The Rich Header page. */
			MX_CI_DOTNET,																			/**< The .NET Inspector page. */
			MX_CI_VALIDATION,																		/**< The Validation page. */
			MX_CI_ADDRESS_CONVERTER,																/**< The Address Converter page. */
			MX_CI_COFF,																				/**< The COFF Inspector page. */
			MX_CI_COMPARISON,																		/**< The File Comparison page. */
		};


		// == Functions.
		/**
		 * Creates the page list and the pages.  Must be called once, after the view is created.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the view exists.
		 * \return Returns true if the pages were created.
		 **/
		bool															Initialize( const CPeObject * _poPeObject );

		/**
		 * Gets the PE Structure tree.
		 *
		 * \return Returns the tree, or nullptr if it was not created.
		 **/
		lsw::CTreeListView *											Tree() const { return m_ptlvTree; }

		/**
		 * Gets the Overview page.
		 *
		 * \return Returns the Overview page, or nullptr if it was not created.
		 **/
		CPeOverviewPage *												Overview() const { return m_popOverview; }

		/**
		 * Gets the Sections page.
		 *
		 * \return Returns the Sections page, or nullptr if it was not created.
		 **/
		CPeSectionsPage *												SectionsPage() const { return m_pspSections; }

		/**
		 * Gets the Imports page.
		 *
		 * \return Returns the Imports page, or nullptr if it was not created.
		 **/
		CPeImportsPage *												ImportsPage() const { return m_pipImports; }

		/**
		 * Gets the Exports page.
		 *
		 * \return Returns the Exports page, or nullptr if it was not created.
		 **/
		CPeExportsPage *												ExportsPage() const { return m_pepExports; }

		/**
		 * Gets the Dependencies page.
		 *
		 * \return Returns the Dependencies page, or nullptr if it was not created.
		 **/
		CPeDependenciesPage *											DependenciesPage() const { return m_pdpDependencies; }

		/**
		 * Gets the Data Directories page.
		 *
		 * \return Returns the Data Directories page, or nullptr if it was not created.
		 **/
		CPeDataDirectoriesPage *										DataDirectoriesPage() const { return m_pddpDataDirectories; }

		/**
		 * Gets the Resources page.
		 *
		 * \return Returns the Resources page, or nullptr if it was not created.
		 **/
		CPeResourcesPage *												ResourcesPage() const { return m_prpResources; }

		/**
		 * Gets the Relocations page.
		 *
		 * \return Returns the Relocations page, or nullptr if it was not created.
		 **/
		CPeRelocationsPage *											RelocationsPage() const { return m_prpRelocations; }

		/**
		 * Gets the Exception Table page.
		 *
		 * \return Returns the Exception Table page, or nullptr if it was not created.
		 **/
		CPeExceptionsPage *												ExceptionsPage() const { return m_pepExceptions; }

		/**
		 * Gets the Load Configuration page.
		 *
		 * \return Returns the Load Configuration page, or nullptr if it was not created.
		 **/
		CPeLoadConfigPage *												LoadConfigPage() const { return m_plcpLoadConfig; }

		/**
		 * Gets the Debug Information page.
		 *
		 * \return Returns the Debug Information page, or nullptr if it was not created.
		 **/
		CPeDebugPage *													DebugPage() const { return m_pdpDebug; }

		/**
		 * Gets the Thread Local Storage page.
		 *
		 * \return Returns the Thread Local Storage page, or nullptr if it was not created.
		 **/
		CPeTlsPage *													TlsPage() const { return m_ptpTls; }

		/**
		 * Gets the Disassembly page.
		 *
		 * \return Returns the Disassembly page, or nullptr if it was not created.
		 **/
		CPeDisassemblyPage *											DisassemblyPage() const { return m_pdpDisassembly; }

		/**
		 * Gets the Strings page.
		 *
		 * \return Returns the Strings page, or nullptr if it was not created.
		 **/
		CPeStringsPage *												StringsPage() const { return m_pspStrings; }

		/**
		 * Gets the Digital Signatures page.
		 *
		 * \return Returns the Digital Signatures page, or nullptr if it was not created.
		 **/
		CPeSignaturesPage *												SignaturesPage() const { return m_pspSignatures; }

		/**
		 * Gets the Entropy page.
		 *
		 * \return Returns the Entropy page, or nullptr if it was not created.
		 **/
		CPeEntropyPage *												EntropyPage() const { return m_pepEntropy; }

		/**
		 * Gets the Rich Header page.
		 *
		 * \return Returns the Rich Header page, or nullptr if it was not created.
		 **/
		CPeRichHeaderPage *												RichHeaderPage() const { return m_prhpRichHeader; }

		/**
		 * Gets the .NET Inspector page.
		 *
		 * \return Returns the .NET Inspector page, or nullptr if it was not created.
		 **/
		CPeDotNetPage *													DotNetPage() const { return m_pdnpDotNet; }

		/**
		 * Gets the Validation page.
		 *
		 * \return Returns the Validation page, or nullptr if it was not created.
		 **/
		CPeValidationPage *												ValidationPage() const { return m_pvpValidation; }

		/**
		 * Gets the Address Converter page.
		 *
		 * \return Returns the Address Converter page, or nullptr if it was not created.
		 **/
		CPeAddressConverterPage *										AddressConverterPage() const { return m_pacpAddress; }

		/**
		 * Gets the COFF Inspector page.
		 *
		 * \return Returns the COFF Inspector page, or nullptr if it was not created.
		 **/
		CPeCoffPage *													CoffPage() const { return m_pcpCoff; }

		/**
		 * Gets the File Comparison page.
		 *
		 * \return Returns the File Comparison page, or nullptr if it was not created.
		 **/
		CPeComparePage *												ComparePage() const { return m_pcpCompare; }

		/**
		 * Gets the shown page.
		 *
		 * \return Returns the shown page.
		 **/
		uint32_t														Page() const { return m_ui32Page; }

		/**
		 * Shows a page.
		 *
		 * \param _ui32Page The page (MX_PAGES).
		 * \param _bFocus If true, the page receives the keyboard focus.
		 * \return Returns false if the page is not implemented.
		 **/
		bool															SetPage( uint32_t _ui32Page, bool _bFocus = false );

		/**
		 * Determines whether a page is implemented.
		 *
		 * \param _ui32Page The page (MX_PAGES).
		 * \return Returns true if the page can be shown.
		 **/
		static bool														PageImplemented( uint32_t _ui32Page ) { return _ui32Page == MX_P_OVERVIEW || _ui32Page == MX_P_STRUCTURE || _ui32Page == MX_P_SECTIONS || _ui32Page == MX_P_IMPORTS || _ui32Page == MX_P_EXPORTS || _ui32Page == MX_P_DEPENDENCIES || _ui32Page == MX_P_DATA_DIRECTORIES || _ui32Page == MX_P_RESOURCES || _ui32Page == MX_P_RELOCATIONS || _ui32Page == MX_P_EXCEPTIONS || _ui32Page == MX_P_LOAD_CONFIG || _ui32Page == MX_P_DEBUG || _ui32Page == MX_P_DISASSEMBLY || _ui32Page == MX_P_TLS || _ui32Page == MX_P_STRINGS || _ui32Page == MX_P_SIGNATURES || _ui32Page == MX_P_ENTROPY || _ui32Page == MX_P_RICH_HEADER || _ui32Page == MX_P_DOTNET || _ui32Page == MX_P_VALIDATION || _ui32Page == MX_P_ADDRESS_CONVERTER || _ui32Page == MX_P_COFF || _ui32Page == MX_P_COMPARISON; }

		/**
		 * Sets the function called after the shown page changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnPageChanged( const std::function<void ()> &_fFunc ) { m_fOnPageChanged = _fFunc; }


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The page list. */
		CPeNavList *													m_pnlNav = nullptr;
		/** The Overview page. */
		CPeOverviewPage *												m_popOverview = nullptr;
		/** The PE Structure tree. */
		lsw::CTreeListView *											m_ptlvTree = nullptr;
		/** The Sections page. */
		CPeSectionsPage *												m_pspSections = nullptr;
		/** The Imports page. */
		CPeImportsPage *												m_pipImports = nullptr;
		/** The Exports page. */
		CPeExportsPage *												m_pepExports = nullptr;
		/** The Dependencies page. */
		CPeDependenciesPage *											m_pdpDependencies = nullptr;
		/** The Data Directories page. */
		CPeDataDirectoriesPage *										m_pddpDataDirectories = nullptr;
		/** The Resources page. */
		CPeResourcesPage *												m_prpResources = nullptr;
		/** The Relocations page. */
		CPeRelocationsPage *											m_prpRelocations = nullptr;
		/** The Exception Table page. */
		CPeExceptionsPage *												m_pepExceptions = nullptr;
		/** The Load Configuration page. */
		CPeLoadConfigPage *												m_plcpLoadConfig = nullptr;
		/** The Debug Information page. */
		CPeDebugPage *													m_pdpDebug = nullptr;
		/** The Thread Local Storage page. */
		CPeTlsPage *													m_ptpTls = nullptr;
		/** The Disassembly page. */
		CPeDisassemblyPage *											m_pdpDisassembly = nullptr;
		/** The Strings page. */
		CPeStringsPage *												m_pspStrings = nullptr;
		/** The Digital Signatures page. */
		CPeSignaturesPage *												m_pspSignatures = nullptr;
		/** The Entropy page. */
		CPeEntropyPage *												m_pepEntropy = nullptr;
		/** The Rich Header page. */
		CPeRichHeaderPage *												m_prhpRichHeader = nullptr;
		/** The .NET Inspector page. */
		CPeDotNetPage *													m_pdnpDotNet = nullptr;
		/** The Validation page. */
		CPeValidationPage *												m_pvpValidation = nullptr;
		/** The Address Converter page. */
		CPeAddressConverterPage *										m_pacpAddress = nullptr;
		/** The COFF Inspector page. */
		CPeCoffPage *													m_pcpCoff = nullptr;
		/** The File Comparison page. */
		CPeComparePage *												m_pcpCompare = nullptr;
		/** The ID of the symbol listener (0 if none). */
		size_t															m_sSymbolListener = 0;
		/** The shown page. */
		uint32_t														m_ui32Page = MX_P_OVERVIEW;
		/** The function called after the shown page changes. */
		std::function<void ()>											m_fOnPageChanged;


		// == Functions.
		/**
		 * Positions the page list and the pages.
		 **/
		void															Layout();

		/**
		 * Gets the width of the page list.
		 *
		 * \return Returns the width of the page list in pixels.
		 **/
		int																NavWidth() const;

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;
	};

}	// namespace mx
