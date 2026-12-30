#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <Layout/LSWMenuLayout.h>
#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	class CWindowMemHack;

	/**
	 * Class CDisassemblerLayout
	 * \brief The layout of the Disassembler window.
	 **/
	class CDisassemblerLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_WINDOW_IDS {
			MX_W_NONE,																				/**< No control. */
			MX_W_MAINWINDOW													= 7700,					/**< The window. */
			MX_W_STATUSBAR,																			/**< The status bar. */
			MX_W_TOOLBAR0,																			/**< The toolbar. */
			MX_W_REBAR0,																				/**< The rebar. */
			MX_W_MAIN_SPLITTER,																		/**< The splitter that holds the listing and the panes. */
			MX_W_CONTEXT_BAR,																		/**< The band below the toolbar. */
			MX_W_LISTING,																			/**< The listing. */
			MX_W_DOCK_WORKSPACE,																		/**< The Workspace pane. */
			MX_W_DOCK_INSPECTOR,																		/**< The Instruction Inspector pane. */
			MX_W_DOCK_REGISTERS,																		/**< The Registers pane. */
			MX_W_DOCK_XREFS,																			/**< The Cross References pane. */
			MX_W_DOCK_FLOW,																			/**< The Control Flow pane. */
			MX_W_PANEL_WORKSPACE,																	/**< The panel of the Workspace pane. */
			MX_W_PANEL_INSPECTOR,																	/**< The panel of the Instruction Inspector pane. */
			MX_W_PANEL_REGISTERS,																	/**< The panel of the Registers pane. */
			MX_W_PANEL_XREFS,																		/**< The panel of the Cross References pane. */
			MX_W_PANEL_FLOW,																			/**< The panel of the Control Flow pane. */
			MX_W_OVERVIEW,																			/**< The overview strip. */
			MX_W_DOCK_NAMES,																			/**< The Names pane. */
			MX_W_DOCK_IMPORTS,																		/**< The Imports pane. */
			MX_W_DOCK_EXPORTS,																		/**< The Exports pane. */
			MX_W_DOCK_SEGMENTS,																		/**< The Segments pane. */
			MX_W_DOCK_STRINGS,																		/**< The Strings pane. */
			MX_W_DOCK_RESULTS,																		/**< The Search Results pane. */
			MX_W_PANEL_NAMES,																		/**< The panel of the Names pane. */
			MX_W_PANEL_IMPORTS,																		/**< The panel of the Imports pane. */
			MX_W_PANEL_EXPORTS,																		/**< The panel of the Exports pane. */
			MX_W_PANEL_SEGMENTS,																		/**< The panel of the Segments pane. */
			MX_W_PANEL_STRINGS,																		/**< The panel of the Strings pane. */
			MX_W_PANEL_RESULTS,																		/**< The panel of the Search Results pane. */
			MX_W_DOCK_CALLS,																			/**< The Call Graph pane. */
			MX_W_DOCK_CALLTREE,																		/**< The Callers and Callees pane. */
			MX_W_PANEL_CALLS,																		/**< The panel of the Call Graph pane. */
			MX_W_PANEL_CALLTREE,																		/**< The panel of the Callers and Callees pane. */
			MX_W_DOCK_PATCHES,																		/**< The Patches pane. */
			MX_W_PANEL_PATCHES,																		/**< The panel of the Patches pane. */
		};

		/** Menu items. */
		enum MX_MENU_IDS {
			MX_M_MENU_BAR													= 7800,					/**< The menu bar. */
			MX_M_MENU_FILE,																			/**< File. */
			MX_M_MENU_EDIT,																			/**< Edit. */
			MX_M_MENU_VIEW,																			/**< View. */
			MX_M_MENU_NAVIGATE,																		/**< Navigate. */
			MX_M_MENU_ANALYZE,																		/**< Analyze. */
			MX_M_MENU_SEARCH,																		/**< Search. */

			MX_M_FILE														= 7820,					/**< The File menu. */
			MX_M_FILE_OPEN,																			/**< File > Open ROM. */
			MX_M_FILE_OPEN_RAW,																		/**< File > Open Raw Binary. */
			MX_M_FILE_PROCESS,																		/**< File > Disassemble Process. */
			MX_M_FILE_CLOSE,																			/**< File > Close. */
			MX_M_FILE_SAVE_PATCHED,																	/**< File > Save Patched File. */
			MX_M_FILE_EXPORT_PATCHES,																/**< File > Export Patches. */
			MX_M_FILE_IMPORT_PATCHES,																/**< File > Import Patches. */
			MX_M_FILE_EXPORT,																		/**< File > Export (assembly, listing, map, C header, or script). */

			MX_M_EDIT														= 7840,					/**< The Edit menu. */
			MX_M_EDIT_COPY,																			/**< Edit > Copy Lines. */
			MX_M_EDIT_COPY_ADDRESS,																	/**< Edit > Copy Address. */
			MX_M_EDIT_COPY_FUNCTION,																	/**< Edit > Copy Function. */
			MX_M_EDIT_COPY_LS_CODE,																	/**< Edit > Copy Function as LS-code. */
			MX_M_EDIT_RENAME,																		/**< Edit > Rename. */
			MX_M_EDIT_COMMENT,																		/**< Edit > Comment. */
			MX_M_EDIT_OPERAND,																		/**< Edit > Operand (a submenu). */
			MX_M_EDIT_DATA,																			/**< Edit > Data (a submenu). */
			MX_M_EDIT_ENUMS,																		/**< Edit > Enumerations. */
			MX_M_EDIT_ASSEMBLE,																		/**< Edit > Assemble. */
			MX_M_EDIT_BYTES,																		/**< Edit > Edit Bytes. */
			MX_M_EDIT_NOP,																			/**< Edit > Fill with NOPs. */
			MX_M_EDIT_REVERT,																		/**< Edit > Revert Change. */
			MX_M_EDIT_REVERT_ALL,																	/**< Edit > Revert All Changes. */
			MX_M_EDIT_EXPORT_SELECTION,																/**< Edit > Export Selection. */

			MX_M_VIEW														= 7860,					/**< The View menu. */
			MX_M_VIEW_WORKSPACE,																		/**< View > Workspace. */
			MX_M_VIEW_INSPECTOR,																		/**< View > Instruction Inspector. */
			MX_M_VIEW_REGISTERS,																		/**< View > Registers. */
			MX_M_VIEW_XREFS,																			/**< View > Cross References. */
			MX_M_VIEW_FLOW,																			/**< View > Control Flow. */
			MX_M_VIEW_LOWERCASE,																		/**< View > Lowercase Mnemonics. */
			MX_M_VIEW_HARDWARE_NAMES,																/**< View > Hardware Register Names. */
			MX_M_VIEW_ARROWS,																		/**< View > Branch Arrows. */
			MX_M_VIEW_BYTES,																			/**< View > Show Bytes. */
			MX_M_VIEW_RESET_LAYOUT,																		/**< View > Reset Pane Layout. */
			MX_M_VIEW_STACK,																			/**< View > Stack Pointer. */
			MX_M_VIEW_OVERVIEW,																		/**< View > Overview Strip. */
			MX_M_VIEW_NAMES,																			/**< View > Names. */
			MX_M_VIEW_IMPORTS,																		/**< View > Imports. */
			MX_M_VIEW_EXPORTS,																		/**< View > Exports. */
			MX_M_VIEW_SEGMENTS,																		/**< View > Segments. */
			MX_M_VIEW_STRINGS,																		/**< View > Strings. */
			MX_M_VIEW_RESULTS,																		/**< View > Search Results. */
			MX_M_VIEW_PATCHES,																		/**< View > Patches. */

			MX_M_NAVIGATE													= 7880,					/**< The Navigate menu. */
			MX_M_NAVIGATE_GOTO,																		/**< Navigate > Go To. */
			MX_M_NAVIGATE_BACK,																		/**< Navigate > Back. */
			MX_M_NAVIGATE_FORWARD,																	/**< Navigate > Forward. */
			MX_M_NAVIGATE_FOLLOW,																	/**< Navigate > Follow Reference. */
			MX_M_NAVIGATE_XREFS,																		/**< Navigate > Show Cross References. */
			MX_M_NAVIGATE_RESET,																		/**< Navigate > Reset Vector. */
			MX_M_NAVIGATE_NMI,																		/**< Navigate > NMI Vector. */
			MX_M_NAVIGATE_IRQ,																		/**< Navigate > IRQ Vector. */
			MX_M_NAVIGATE_PC,																		/**< Navigate > Program Counter. */
			MX_M_NAVIGATE_NEXT_FUNCTION,																/**< Navigate > Next Function. */
			MX_M_NAVIGATE_PREV_FUNCTION,																/**< Navigate > Previous Function. */
			MX_M_NAVIGATE_JUMP,																		/**< Navigate > Jump Anywhere. */
			MX_M_NAVIGATE_HISTORY,																	/**< Navigate > History. */
			MX_M_NAVIGATE_NEXT_USE,																	/**< Navigate > Next Use of the Highlighted Word. */
			MX_M_NAVIGATE_PREV_USE,																	/**< Navigate > Previous Use of the Highlighted Word. */

			MX_M_ANALYZE													= 7900,					/**< The Analyze menu. */
			MX_M_ANALYZE_AGAIN,																		/**< Analyze > Analyze Again. */
			MX_M_ANALYZE_CODE,																		/**< Analyze > Mark as Code. */
			MX_M_ANALYZE_DATA,																		/**< Analyze > Mark as Data. */
			MX_M_ANALYZE_FUNCTION,																	/**< Analyze > Create Function. */
			MX_M_ANALYZE_UNDEFINE,																	/**< Analyze > Undefine. */
			MX_M_ANALYZE_UNDOCUMENTED,																/**< Analyze > Follow Undocumented Opcodes. */
			MX_M_ANALYZE_LIVE_SYNC,																	/**< Analyze > Live Sync. */
			MX_M_ANALYZE_FOLLOW_PC,																	/**< Analyze > Follow Program Counter. */
			MX_M_ANALYZE_SWITCH_MODE,																/**< Analyze > Switch ARM/Thumb. */

			MX_M_OPERAND													= 7920,					/**< The Operand menu. */
			MX_M_OPERAND_DEFAULT,																	/**< Operand > Default. */
			MX_M_OPERAND_HEX,																		/**< Operand > Hexadecimal. */
			MX_M_OPERAND_DECIMAL,																	/**< Operand > Decimal. */
			MX_M_OPERAND_BINARY,																		/**< Operand > Binary. */
			MX_M_OPERAND_CHAR,																		/**< Operand > Character. */
			MX_M_OPERAND_OFFSET,																		/**< Operand > Offset. */
			MX_M_OPERAND_ENUM,																		/**< Operand > Enumeration. */
			MX_M_OPERAND_TOGGLE,																		/**< Switches an operand between hexadecimal and decimal (H). */

			MX_M_DATA														= 7935,					/**< The Data menu. */
			MX_M_DATA_BYTE,																			/**< Data > Byte. */
			MX_M_DATA_WORD,																			/**< Data > Word. */
			MX_M_DATA_DWORD,																			/**< Data > Double Word. */
			MX_M_DATA_QWORD,																			/**< Data > Quad Word. */
			MX_M_DATA_FLOAT,																			/**< Data > Float. */
			MX_M_DATA_DOUBLE,																		/**< Data > Double. */
			MX_M_DATA_POINTER,																		/**< Data > Pointer. */
			MX_M_DATA_STRING,																		/**< Data > String. */
			MX_M_DATA_STRING16,																		/**< Data > UTF-16 String. */
			MX_M_DATA_ARRAY,																			/**< Data > Array. */
			MX_M_DATA_UNDEFINE,																		/**< Data > Undefine. */

			MX_M_CONTEXT_BASE												= 7950,					/**< The first ID of context-menu commands. */

			MX_M_SEARCH														= 7960,					/**< The Search menu. */
			MX_M_SEARCH_FIND,																		/**< Search > Find. */
			MX_M_SEARCH_BYTES,																		/**< Search > Find Bytes. */
			MX_M_SEARCH_TEXT,																		/**< Search > Find Text in the Listing. */
			MX_M_SEARCH_NEXT,																		/**< Search > Find Next. */
			MX_M_SEARCH_PREVIOUS,																	/**< Search > Find Previous. */
			MX_M_SEARCH_STOP,																		/**< Search > Stop Searching. */

			MX_M_VIEW_CALLS													= 7970,					/**< View > Call Graph. */
			MX_M_VIEW_CALLTREE,																		/**< View > Callers and Callees. */
		};


		// == Functions.
		/**
		 * Creates the Disassembler window.
		 *
		 * \param _pwParent The parent.
		 * \param _pmhMemHack The MemHack object (for disassembling the emulated process).
		 * \return Returns the window, or nullptr on failure.
		 **/
		static CWidget *													CreateDisassemblerWindow( CWidget * _pwParent, CWindowMemHack * _pmhMemHack );

		/**
		 * Creates a dockable pane of the Disassembler window.
		 *
		 * \param _pwParent The dock target the pane is created in.
		 * \param _wId The ID of the pane.
		 * \param _swsTitle The title of the pane.
		 * \param _dwWidth The initial width.
		 * \param _dwHeight The initial height.
		 * \return Returns the pane, or nullptr on failure.
		 **/
		static CWidget *													CreateDock( CWidget * _pwParent, WORD _wId, const CSecureWString &_swsTitle, DWORD _dwWidth, DWORD _dwHeight );


	protected :
		// == Members.
		/** The layout of the window. */
		static LSW_WIDGET_LAYOUT											m_wlMainWindow[];
		/** The layout of a dockable pane. */
		static LSW_WIDGET_LAYOUT											m_wlDock[];
		/** The menu bar. */
		static LSW_MENU_ITEM												m_miMenuBar[];
		/** The File menu. */
		static LSW_MENU_ITEM												m_miFileMenu[];
		/** The Edit menu. */
		static LSW_MENU_ITEM												m_miEditMenu[];
		/** The View menu. */
		static LSW_MENU_ITEM												m_miViewMenu[];
		/** The Navigate menu. */
		static LSW_MENU_ITEM												m_miNavigateMenu[];
		/** The Analyze menu. */
		static LSW_MENU_ITEM												m_miAnalyzeMenu[];
		/** The Search menu. */
		static LSW_MENU_ITEM												m_miSearchMenu[];
		/** The Operand menu. */
		static LSW_MENU_ITEM												m_miOperandMenu[];
		/** The Data menu. */
		static LSW_MENU_ITEM												m_miDataMenu[];
		/** The menus. */
		static LSW_MENU_LAYOUT												m_miMenus[];
	};

}	// namespace mx
