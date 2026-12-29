#pragma once

#include "../Disassembler/MXDisasmDocument.h"
#include "../Disassembler/MXDisasmRawSource.h"
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmListingView.h"
#include "MXDisasmPanels.h"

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
			MX_D_TOTAL,																				/**< The number of panes. */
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
