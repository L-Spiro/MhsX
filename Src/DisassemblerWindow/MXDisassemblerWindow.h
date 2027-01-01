#pragma once

#include "../Disassembler/MXDisasmDocument.h"
#include "../Disassembler/MXDisasmRawSource.h"
#include "../Disassembler/MXDisasmSearch.h"
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmCallTreePanel.h"
#include "MXDisasmListingView.h"
#include "MXDisasmOverviewBar.h"
#include "MXDisasmPanels.h"
#include "MXDisasmTablePanel.h"

#include <ImageList/LSWImageList.h>
#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>
#include <MultiSplitter/LSWMultiSplitter.h>
#include <StatusBar/LSWStatusBar.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	class CWindowMemHack;

	/**
	 * Class CDisassemblerWindow
	 * \brief The Disassembler: a listing of a NES ROM or of the memory of a running emulator, with dockable panes for the workspace,
	 *	the instruction inspector, the registers, and cross references.
	 **/
	class CDisassemblerWindow : public lsw::CMainWindow, public CDisasmViewHost {
	public :
		CDisassemblerWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CDisassemblerWindow();


		// == Enumerations.
		/** Toolbar images. */
		enum MX_IMAGES {
			MX_I_OPEN,																				/**< Open ROM. */
			MX_I_PROCESS,																			/**< Disassemble the emulated process. */
			MX_I_BACK,																				/**< Back. */
			MX_I_FORWARD,																			/**< Forward. */
			MX_I_GOTO,																				/**< Go To. */
			MX_I_ANALYZE,																			/**< Analyze Again. */
			MX_I_COPY,																				/**< Copy. */
			MX_I_WORKSPACE,																			/**< The Workspace pane. */
			MX_I_INSPECTOR,																			/**< The Instruction Inspector pane. */
			MX_I_REGISTERS,																			/**< The Registers pane. */
			MX_I_XREFS,																				/**< The Cross References pane. */
			MX_I_FLOW,																				/**< The Control Flow pane. */
			MX_I_LIVE,																				/**< Live Sync. */
			MX_I_TOTAL,																				/**< The number of images. */
		};

		/** Docks. */
		enum MX_DOCKS {
			MX_D_WORKSPACE,																			/**< The Workspace pane. */
			MX_D_INSPECTOR,																			/**< The Instruction Inspector pane. */
			MX_D_REGISTERS,																			/**< The Registers pane. */
			MX_D_XREFS,																				/**< The Cross References pane. */
			MX_D_FLOW,																				/**< The Control Flow pane. */
			MX_D_NAMES,																				/**< The Names pane. */
			MX_D_IMPORTS,																			/**< The Imports pane. */
			MX_D_EXPORTS,																			/**< The Exports pane. */
			MX_D_SEGMENTS,																			/**< The Segments pane. */
			MX_D_STRINGS,																			/**< The Strings pane. */
			MX_D_RESULTS,																			/**< The Search Results pane. */
			MX_D_PATCHES,																			/**< The Patches pane. */
			MX_D_CALLS,																				/**< The Call Graph pane. */
			MX_D_CALLTREE,																			/**< The Callers and Callees pane. */
			MX_D_TOTAL,																				/**< The number of panes. */
			MX_D_DEFAULT													= MX_D_NAMES,			/**< The number of panes shown when the window opens (the rest are shown when asked for). */
			MX_D_FIRST_TABLE												= MX_D_NAMES,			/**< The first pane that is a table. */
			MX_D_TABLES														= MX_D_PATCHES + 1 - MX_D_FIRST_TABLE,	/**< The number of panes that are tables. */
		};

		/** Status bar parts. */
		enum MX_STATUS_PARTS {
			MX_SB_MESSAGE,																			/**< Messages and the analysis summary. */
			MX_SB_ADDRESS,																			/**< The address of the caret. */
			MX_SB_OFFSET,																			/**< The file offset of the caret. */
			MX_SB_BANK,																				/**< The bank of the caret. */
			MX_SB_CYCLES,																			/**< The cycles of the instruction at the caret. */
			MX_SB_TOTAL,																				/**< The number of parts. */
		};

		/** Timers. */
		enum MX_TIMERS : UINT_PTR {
			MX_T_LIVE														= 0x4D44,				/**< Live Sync. */
			MX_T_SEARCH														= 0x4D45,				/**< Searching the listing a part at a time. */
		};


		// == Functions.
		/**
		 * Opens a file: a NES ROM, a Windows executable (EXE, DLL, SYS, and so on), or any other file as raw bytes (the user chooses the
		 *	instruction set and where the bytes go).
		 *
		 * \param _wsPath The path of the file.
		 * \param _bRaw If true, the file is opened as raw bytes even if it is an executable or a ROM.
		 * \return Returns true if the file was opened.
		 **/
		bool																OpenFile( const std::wstring &_wsPath, bool _bRaw = false );

		/**
		 * Opens bytes as a raw binary after asking the user for the instruction set and where the bytes go.
		 *
		 * \param _vFile The bytes of the file.
		 * \param _swsName The name of the file.
		 * \return Returns true if the file was opened (false if the user cancelled or the bytes could not be placed).
		 **/
		bool																OpenRaw( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName );

		/**
		 * Opens a file if it is not the file being disassembled already, then moves the caret to the address at which a byte of the
		 *	file is seen.  Used by other tools (such as PE Works) to show a place of a file in the disassembler.
		 *
		 * \param _wsPath The path of the file.
		 * \param _ui64Offset The offset of the byte in the file.
		 * \param _bFunction If true and the analysis did not find code at the address, a function is marked there and the file is
		 *	analyzed again.
		 * \return Returns true if the file is open and the caret was moved.
		 **/
		bool																OpenAndSelect( const std::wstring &_wsPath, uint64_t _ui64Offset, bool _bFunction );

		/**
		 * Disassembles the process MHS X is attached to: the emulated memory if Emulation View is on, otherwise the modules of the
		 *	process itself.
		 *
		 * \return Returns true if the process was opened.
		 **/
		bool																OpenProcess();

		/**
		 * Disassembles the modules of the (non-emulated) process MHS X is attached to.
		 *
		 * \return Returns true if the process was opened.
		 **/
		bool																OpenNativeProcess();

		/**
		 * Informs the window that MHS X began viewing emulated memory (Emulation View was turned on).  The emulated memory is
		 *	disassembled unless a file is open, which is left alone (the status bar says how to switch).
		 *
		 * \return Returns true if the emulated memory is now being disassembled.
		 **/
		bool																EmulationStarted();

		/**
		 * Determines whether the window shows a file (which EmulationStarted() leaves alone).
		 *
		 * \return Returns true if a file is open.
		 **/
		bool																ShowsFile() const { return m_ddDoc.Source() != nullptr && !m_wsFilePath.empty(); }

		/**
		 * Handles WM_INITDIALOG.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													InitDialog() override;

		/**
		 * Handles WM_COMMAND.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The command.
		 * \param _pwSrc The control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles WM_COMMAND from the menu.
		 *
		 * \param _wId The command.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MenuCommand( WORD _wId ) override { return Command( 0, _wId, nullptr ); }

		/**
		 * Handles WM_CLOSE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Close() override;

		/**
		 * Handles WM_ERASEBKGND.
		 *
		 * \param _hDc The device context.
		 * \return Returns LSW_H_HANDLED.
		 **/
		virtual LSW_HANDLED													EraseBkgnd( HDC _hDc ) override;

		/**
		 * Handles WM_SIZE.
		 *
		 * \param _wParam The type of resizing.
		 * \param _lWidth The new width.
		 * \param _lHeight The new height.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * Handles WM_TIMER.
		 *
		 * \param _uiptrId The timer.
		 * \param _tpProc The callback.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc ) override;

		/**
		 * Handles WM_INITMENUPOPUP.
		 *
		 * \param _hMenu The menu.
		 * \param _wPos The position of the menu.
		 * \param _bIsWindowMenu TRUE for the window menu.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													InitMenuPopup( HMENU _hMenu, WORD _wPos, BOOL _bIsWindowMenu ) override;

		/**
		 * Handles TBN_GETINFOTIPW.
		 *
		 * \param _pgitTip The notification data.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													TbnGetInfoTip( LPNMTBGETINFOTIPW _pgitTip ) override;

		/**
		 * Handles TBN_DROPDOWN: shows the history under the Back and Forward buttons.
		 *
		 * \param _lptbToolBar The notification data.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													TbnDropDown( LPNMTOOLBARW _lptbToolBar ) override;

		/**
		 * Gets the part of the client area left for the splitter.
		 *
		 * \param _pwChild The child asking.
		 * \return Returns the rectangle.
		 **/
		virtual const LSW_RECT												VirtualClientRect( const CWidget * _pwChild ) const override;

		/**
		 * Informs the window that a child was removed.
		 *
		 * \param _pwChild The child.
		 **/
		virtual void														ChildWasRemoved( const CWidget * _pwChild ) override;

		/**
		 * Gets the document.
		 *
		 * \return Returns the document.
		 **/
		virtual CDisasmDocument &											DisasmDocument() override { return m_ddDoc; }

		/**
		 * Shows an address in the listing.
		 *
		 * \param _ui64Address The address.
		 * \param _bRecord If true, the address is added to the navigation history.
		 **/
		virtual void														GoTo( uint64_t _ui64Address, bool _bRecord ) override;

		/**
		 * Informs the window that the caret of the listing moved.
		 *
		 * \param _ui64Address The address of the caret.
		 **/
		virtual void														CaretMoved( uint64_t _ui64Address ) override;

		/**
		 * Runs a command.
		 *
		 * \param _wId The command.
		 **/
		virtual void														RunCommand( WORD _wId ) override { Command( 0, _wId, nullptr ); }

		/**
		 * Shows text in the status bar.
		 *
		 * \param _swsText The text.
		 * \param _bWarning If true, the text is a warning.
		 **/
		virtual void														ViewStatus( const CSecureWString &_swsText, bool _bWarning ) override;

		/**
		 * Gets the address of the instruction the CPU of the space being viewed is executing (when live): where the instruction starts
		 *	if the emulator says so, otherwise PC (which can be in the middle of an instruction).
		 *
		 * \param _ui64Address Receives the address.
		 * \param _bExact Receives true if the address is known to be the start of the instruction.
		 * \return Returns true if the address is known.
		 **/
		virtual bool														CurrentInstruction( uint64_t &_ui64Address, bool &_bExact ) const override;

		/**
		 * Views another space.
		 *
		 * \param _sSpace The index of the space.
		 **/
		virtual void														SpaceChosen( size_t _sSpace ) override;

		/**
		 * Selects a bank.
		 *
		 * \param _ui32Bank The bank.
		 **/
		virtual void														BankChosen( uint32_t _ui32Bank ) override;

		/**
		 * Goes to an address or symbol typed by the user.
		 *
		 * \param _wsText The text.
		 * \return Returns true if the text named an address.
		 **/
		virtual bool														GoToText( const std::wstring &_wsText ) override;

		/**
		 * Sets the label at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsName The label (empty to remove).
		 **/
		virtual void														LabelEdited( uint64_t _ui64Address, const CSecureWString &_swsName ) override;

		/**
		 * Changes bytes of the space being viewed and shows the result.
		 *
		 * \param _ui64Address The first address.
		 * \param _vBytes The new bytes.
		 * \param _swsText What was written, for the list of changes.
		 * \return Returns a CDisasmDocument::MX_PATCH_RESULTS value.
		 **/
		virtual uint32_t													ApplyPatch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText ) override;

		/**
		 * Puts back the bytes that changes replaced.
		 *
		 * \param _vIds The IDs of the changes.
		 * \return Returns the number of changes undone.
		 **/
		virtual size_t														RevertPatches( const std::vector<uint32_t> &_vIds ) override;

		/**
		 * Sets the comment at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsText The comment (empty to remove).
		 **/
		virtual void														CommentEdited( uint64_t _ui64Address, const CSecureWString &_swsText ) override;

		/**
		 * Gives the keyboard focus to the listing.
		 **/
		virtual void														FocusListing() override;

		/**
		 * Shows an address of any space, selecting a bank first if needed, and adds the place being left to the navigation history.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank to select, or CDisasmSource::MX_SV_NO_BANK to keep the selected bank.
		 * \param _ui64Address The address.
		 **/
		virtual void														NavigateTo( size_t _sSpace, uint32_t _ui32Bank, uint64_t _ui64Address ) override;

		/**
		 * Highlights every use of a word (a register, a name, a number, or a mnemonic) in the views, or stops highlighting.
		 *
		 * \param _wsWord The word (empty to stop highlighting).
		 * \param _ui8Kind The MX_DIS_TOKEN_KIND of the word (registers match every register they are part of or that is part of them).
		 **/
		virtual void														SetHighlight( const std::wstring &_wsWord, uint8_t _ui8Kind ) override;

		/**
		 * Gets the highlighted word.
		 *
		 * \return Returns the word, or an empty string.
		 **/
		virtual const std::wstring &										HighlightWord() const override { return m_wsHighlight; }

		/**
		 * Determines whether a word is a use of the highlighted word.
		 *
		 * \param _wsText The word.
		 * \param _ui8Kind The MX_DIS_TOKEN_KIND of the word.
		 * \return Returns true if the word should be highlighted.
		 **/
		virtual bool														HighlightMatches( const std::wstring &_wsText, uint8_t _ui8Kind ) const override;

		/**
		 * Gets what the listing shows.
		 *
		 * \param _ui64First Receives the address of the first visible line.
		 * \param _ui64Last Receives the last address of the last visible line.
		 * \param _ui64Caret Receives the address of the caret.
		 * \return Returns true if the listing shows lines.
		 **/
		virtual bool														ListingView( uint64_t &_ui64First, uint64_t &_ui64Last, uint64_t &_ui64Caret ) const override;

		/**
		 * Informs the window that the listing scrolled.
		 **/
		virtual void														ListingScrolled() override;

		/**
		 * Prepares to create the window.  Creates the window class if needed.
		 **/
		static void															PrepareWindow();


	protected :
		// == Types.
		/** A place in the navigation history. */
		struct MX_PLACE {
			size_t															sSpace = 0;												/**< The space. */
			uint32_t														ui32Bank = 0;											/**< The bank of the space. */
			uint64_t														ui64Address = 0;										/**< The address. */
			size_t															sDock = SIZE_MAX;										/**< The pane that had the keyboard focus (SIZE_MAX for the listing). */
		};


		// == Members.
		/** The MemHack object. */
		CWindowMemHack *													m_pmhMemHack;
		/** The document. */
		CDisasmDocument														m_ddDoc;
		/** The toolbar images. */
		CImageList															m_iImages;
		/** The indices of the toolbar images. */
		INT																	m_iImageMap[MX_I_TOTAL];
		/** The context band. */
		CDisasmContextBar *													m_pdcbContext = nullptr;
		/** The listing. */
		CDisasmListingView *												m_pdlvListing = nullptr;
		/** The docks. */
		CDisasmDock *														m_pddDocks[MX_D_TOTAL] = {};
		/** The Workspace panel. */
		CDisasmWorkspacePanel *												m_pdwpWorkspace = nullptr;
		/** The Inspector panel. */
		CDisasmInspectorPanel *												m_pdipInspector = nullptr;
		/** The Registers panel. */
		CDisasmRegistersPanel *												m_pdrpRegisters = nullptr;
		/** The Cross References panel. */
		CDisasmXrefPanel *													m_pdxpXrefs = nullptr;
		/** The Control Flow panel. */
		CDisasmFlowPanel *													m_pdfpFlow = nullptr;
		/** The Call Graph panel. */
		CDisasmFlowPanel *													m_pdfpCalls = nullptr;
		/** The Callers and Callees panel. */
		CDisasmCallTreePanel *												m_pdctTree = nullptr;
		/** The panels of the panes that are tables (Names, Imports, Exports, Segments, Strings, Search Results). */
		CDisasmTablePanel *													m_pdtpTables[MX_D_TABLES] = {};
		/** The overview strip. */
		CDisasmOverviewBar *												m_pdobOverview = nullptr;
		/** True to show the overview strip. */
		bool																m_bOverview = true;
		/** The highlighted word. */
		std::wstring														m_wsHighlight;
		/** The register the highlighted register is part of (if it is a register). */
		std::wstring														m_wsHighlightFamily;
		/** The MX_DIS_TOKEN_KIND of the highlighted word. */
		uint8_t																m_ui8HighlightKind = MX_DTK_TEXT;
		/** The last search. */
		CDisasmSearch::MX_QUERY												m_qQuery;
		/** True once something was searched for. */
		bool																m_bQuery = false;
		/** Recent searches, the most recent first. */
		std::vector<std::wstring>											m_vSearchHistory;
		/** Recent instructions and bytes typed into the Assemble dialog, the most recent first. */
		std::vector<std::wstring>											m_vAsmHistory;
		/** The full path of the file being viewed (empty for processes). */
		std::wstring														m_wsFilePath;
		/** True to fill the rest of the last instruction replaced with NOPs when assembling. */
		bool																m_bAsmFill = true;
		/** True to keep the Assemble dialog open and go on to the next instruction. */
		bool																m_bAsmKeep = false;
		/** The address of the last match (so that Find Next moves past it). */
		uint64_t															m_ui64LastHit = 0;
		/** True if m_ui64LastHit is set. */
		bool																m_bLastHit = false;
		/** The search of the listing being done a part at a time. */
		CDisasmSearch::MX_LISTING_SCAN										m_lsScan;
		/** True while the listing is being searched. */
		bool																m_bScanning = false;
		/** The revision of the document being searched. */
		uint64_t															m_ui64ScanRevision = 0;
		/** Places to go back to. */
		std::vector<MX_PLACE>												m_vBack;
		/** Places to go forward to. */
		std::vector<MX_PLACE>												m_vForward;
		/** True while Live Sync is on. */
		bool																m_bLive = false;
		/** True to follow the program counter while Live Sync is on. */
		bool																m_bFollowPc = false;
		/** True to show bytes. */
		bool																m_bShowBytes = true;
		/** True to show branch arrows. */
		bool																m_bArrows = true;
		/** True to show the height of the stack. */
		bool																m_bShowStack = true;
		/** The registers. */
		CDisasmDocument::MX_CPU												m_cCpu;
		/** True if m_cCpu was read. */
		bool																m_bHaveCpu = false;
		/** The options last used to open a raw binary. */
		CDisasmRawSource::MX_OPTIONS										m_oRawOptions;
		/** m_oRawOptions holds choices the user made. */
		bool																m_bRawOptions = false;
		/** The export format last chosen (CDisasmExport::MX_FORMATS). */
		uint8_t																m_ui8ExportFormat = 0;
		/** The name of the source. */
		CSecureWString														m_swsSourceTitle;
		/** The details of the source. */
		CSecureWString														m_swsSourceDetails;
		/** The message shown in the status bar (until the caret moves). */
		CSecureWString														m_swsMessage;
		/** True if m_swsMessage is a warning. */
		bool																m_bMessageWarning = false;
		/** The window class. */
		static ATOM															m_aAtom;


		// == Functions.
		/**
		 * Gets the splitter.
		 *
		 * \return Returns the splitter.
		 **/
		CMultiSplitter *													MultiSplitter();

		/**
		 * Gets the status bar.
		 *
		 * \return Returns the status bar.
		 **/
		CStatusBar *														StatusBar();

		/**
		 * Gets the status bar.
		 *
		 * \return Returns the status bar.
		 **/
		const CStatusBar *													StatusBar() const;

		/**
		 * Shows a dock, creating it if needed.
		 *
		 * \param _sDock The MX_DOCKS value.
		 **/
		void																ShowDock( size_t _sDock );

		/**
		 * Determines whether a pane is best seen wide (tables, graphs, and lists with many columns) rather than tall and thin.  Wide
		 *	panes share the tabs under the listing with the Cross References pane; thin panes go beside them.
		 *
		 * \param _sDock The MX_DOCKS value.
		 * \return Returns true if the pane is wide.
		 **/
		static bool															IsWideDock( size_t _sDock );

		/**
		 * Docks a pane where it goes by default: the Workspace at the left, the Instruction Inspector and the Registers at the right,
		 *	the Cross References under the listing, the Control Flow to the right of the Cross References, and every other (wide) pane in
		 *	a tab beside the Cross References or another wide pane.
		 *
		 * \param _sDock The MX_DOCKS value.
		 * \param _pddDock The dock of the pane.
		 * \return Returns true if the pane was docked.
		 **/
		bool																DockAtDefault( size_t _sDock, CDisasmDock * _pddDock );

		/**
		 * Hides a dock (destroys it) or shows it.
		 *
		 * \param _sDock The MX_DOCKS value.
		 **/
		void																ToggleDock( size_t _sDock );

		/**
		 * Puts every pane back where it starts (closing and recreating them).
		 **/
		void																ResetLayout();

		/**
		 * Updates everything after the document changed.
		 **/
		void																DocumentChanged();

		/**
		 * Updates the panes that follow the caret.
		 **/
		void																UpdateCaretPanes();

		/**
		 * Updates the status bar.
		 **/
		void																UpdateStatus();

		/**
		 * Sets the widths of the parts of the status bar.
		 **/
		void																UpdateStatusParts();

		/**
		 * Updates the toolbar.
		 **/
		void																UpdateToolbar();

		/**
		 * Places the context band.
		 **/
		void																PlaceContextBar();

		/**
		 * Describes the source in the Workspace pane and the title bar.
		 **/
		void																DescribeSource();

		/**
		 * Reads the registers of the CPU (live sources).
		 **/
		void																ReadCpu();

		/**
		 * Gets the current place.
		 *
		 * \return Returns the current place.
		 **/
		MX_PLACE															CurrentPlace() const;

		/**
		 * Goes to a place.
		 *
		 * \param _pPlace The place.
		 **/
		void																GoToPlace( const MX_PLACE &_pPlace );

		/**
		 * Copies text to the clipboard.
		 *
		 * \param _swsText The text.
		 **/
		void																CopyText( const CSecureWString &_swsText );

		/**
		 * Goes to the next or previous function.
		 *
		 * \param _bNext True for the next function.
		 **/
		void																StepFunction( bool _bNext );

		/**
		 * Goes to the target of a vector.
		 *
		 * \param _ui8Kind The CDisasmAnalysis::MX_ENTRY_KINDS value.
		 **/
		void																GoToEntry( uint8_t _ui8Kind );

		/**
		 * Sets an override at the caret and analyzes again.
		 *
		 * \param _ui8Override The CDisasmAnalysis::MX_OVERRIDES value.
		 **/
		void																OverrideCaret( uint8_t _ui8Override );

		/**
		 * Decodes the code at the caret in the other instruction set (ARM or Thumb) and analyzes again.
		 **/
		void																SwitchModeCaret();

		/**
		 * Updates everything after the user changed how the caret line is shown, keeping the caret where it was.
		 *
		 * \param _ui64Caret The address of the caret.
		 **/
		void																AfterEdit( uint64_t _ui64Caret );

		/**
		 * Defines data at the caret.
		 *
		 * \param _ui8Type The CDisasmDocument::MX_DATA_TYPES value.
		 **/
		void																DefineCaret( uint8_t _ui8Type );

		/**
		 * Marks the caret line as data, or, if it already is data, cycles its size (byte, word, double word, quad word).
		 **/
		void																CycleData();

		/**
		 * Asks for the number of elements of an array and makes the data at the caret an array.
		 **/
		void																ArrayCaret();

		/**
		 * Sets how the operand of the instruction at the caret is shown.
		 *
		 * \param _ui8Kind The CDisasmDocument::MX_OPERAND_KINDS value.
		 **/
		void																FormatCaretOperand( uint8_t _ui8Kind );

		/**
		 * Shows a menu of enumerations for the operand of the instruction at the caret.
		 **/
		void																ChooseEnum();

		/**
		 * Shows the Enumerations dialog.
		 **/
		void																EditEnums();

		/**
		 * Turns Live Sync on or off.
		 *
		 * \param _bOn True to turn it on.
		 **/
		void																SetLive( bool _bOn );

		/**
		 * Forgets everything about the source that was being viewed (the history, the highlighted word, and searches).
		 **/
		void																ForgetSource();

		/**
		 * Asks whether to save changes to the file that have not been saved, before the file is closed.
		 *
		 * \return Returns false if the user cancelled (the file must stay open).
		 **/
		bool																ConfirmDiscardPatches();

		/**
		 * Asks where to save the file with its changes and saves it.
		 *
		 * \return Returns true if the file was saved.
		 **/
		bool																SavePatchedFile();

		/**
		 * Asks where to save the changes as an IPS or x64dbg patch and saves them.
		 **/
		void																ExportPatches();

		/**
		 * Asks for a format and a file and exports the space being viewed (or the selected lines) as assembly source, a listing, a
		 *	map, a C header, or a script for IDA or Ghidra.
		 *
		 * \param _bSelection True to export only the selected lines.
		 **/
		void																ExportListing( bool _bSelection );

		/**
		 * Asks for an IPS or x64dbg patch and applies it.
		 **/
		void																ImportPatches();

		/**
		 * Shows the Assemble dialog at the caret.
		 *
		 * \param _bBytes True to type bytes rather than an instruction.
		 **/
		void																AssembleAtCaret( bool _bBytes );

		/**
		 * Replaces the selected lines with NOPs.
		 **/
		void																FillWithNops();

		/**
		 * Puts back the original bytes of the changes in the selected lines.
		 **/
		void																RevertSelection();

		/**
		 * Gets the pane that has the keyboard focus.
		 *
		 * \return Returns the MX_DOCKS value, or SIZE_MAX if no pane has the focus.
		 **/
		size_t																FocusedDock() const;

		/**
		 * Adds a place to the history of places to go back to.
		 *
		 * \param _pPlace The place.
		 **/
		void																Remember( const MX_PLACE &_pPlace );

		/**
		 * Describes a place of the navigation history.
		 *
		 * \param _pPlace The place.
		 * \return Returns the description.
		 **/
		std::wstring														PlaceText( const MX_PLACE &_pPlace ) const;

		/**
		 * Shows a menu of the navigation history and goes to the place chosen.
		 *
		 * \param _iX The horizontal position of the menu, in screen coordinates.
		 * \param _iY The vertical position of the menu, in screen coordinates.
		 * \param _bBack True to list places to go back to.
		 * \param _bForward True to list places to go forward to.
		 **/
		void																ShowHistoryMenu( int _iX, int _iY, bool _bBack, bool _bForward );

		/**
		 * Goes back or forward through the navigation history.
		 *
		 * \param _bBack True to go back, false to go forward.
		 * \param _sSteps The number of places to move.
		 **/
		void																StepHistory( bool _bBack, size_t _sSteps );

		/**
		 * Shows Jump Anywhere and goes to the place chosen.
		 **/
		void																JumpAnywhere();

		/**
		 * Shows the Find dialog and searches.
		 *
		 * \param _ui8Kind The CDisasmSearch::MX_SEARCH_KINDS value to start with, or CDisasmSearch::MX_SK_TOTAL for the last one used.
		 **/
		void																ShowSearch( uint8_t _ui8Kind );

		/**
		 * Searches with the last search.
		 *
		 * \param _bReverse True to search in the other direction.
		 **/
		void																RunSearch( bool _bReverse );

		/**
		 * Reads more of the listing for the search being done a part at a time, and shows what was found once it is done.
		 **/
		void																StepScan();

		/**
		 * Stops searching the listing.
		 *
		 * \param _bTell True to say that the search stopped.
		 **/
		void																StopScan( bool _bTell );

		/**
		 * Lists matches in the Search Results pane.
		 *
		 * \param _vHits The matches.
		 * \param _bTruncated True if there were more matches than are listed.
		 **/
		void																ShowResults( const std::vector<CDisasmSearch::MX_HIT> &_vHits, bool _bTruncated );

		/**
		 * Gets the panel of a pane that is a table.
		 *
		 * \param _sDock The MX_DOCKS value.
		 * \return Returns the panel, or nullptr.
		 **/
		CDisasmTablePanel *													TablePanel( size_t _sDock ) const { return (_sDock >= MX_D_FIRST_TABLE && _sDock < MX_D_FIRST_TABLE + MX_D_TABLES) ? m_pdtpTables[_sDock-MX_D_FIRST_TABLE] : nullptr; }

		/**
		 * Appends a shortcut to the text of a menu item.
		 *
		 * \param _hMenu The menu.
		 * \param _uiId The ID of the item.
		 * \param _bMods FCONTROL, FSHIFT, FALT.
		 * \param _wKey The virtual key.
		 **/
		static void															AddShortcutText( HMENU _hMenu, UINT _uiId, BYTE _bMods, WORD _wKey );
	};

}	// namespace mx
